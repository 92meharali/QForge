#include "qsim/simulator.hpp"

#include "qsim/gates.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace qsim {

Simulator::Simulator(int num_qubits) : state_(num_qubits) {
    reset();
}

void Simulator::set_initial_state(InitialStatePreset preset) {
    initial_preset_ = preset;
}

void Simulator::set_collapse_on_measure(bool collapse) {
    collapse_on_measure_ = collapse;
}

void Simulator::set_noise(double probability) {
    noise_ = std::clamp(probability, 0.0, 1.0);
}

void Simulator::set_noise_seed(std::uint32_t seed) {
    noise_seed_ = seed ? seed : 1;
}

bool Simulator::uses_branches() const {
    return noise_ > 0 || reuses_measured_qubit(circuit_);
}

int Simulator::trajectories() const {
    if (noise_ <= 0) return 1;
    const int n = state_.num_qubits();
    if (n <= 8) return 48;
    if (n <= 12) return 16;
    if (n <= 16) return 6;
    return 2;
}

std::size_t Simulator::branch_limit() const {
    const std::size_t bytes = std::max<std::size_t>(1, state_.size() * sizeof(Complex));
    const std::size_t room = std::size_t{1} << 28;  // 256 MB of live branches
    std::size_t limit = room / bytes;
    if (limit < 2) limit = 2;
    if (limit > 4096) limit = 4096;
    return limit;
}

void Simulator::apply_initial_state() {
    state_.reset();
    switch (initial_preset_) {
        case InitialStatePreset::AllZero:
            break;
        case InitialStatePreset::AllOne:
            state_.collapse((1 << state_.num_qubits()) - 1);
            break;
        case InitialStatePreset::Q0Plus:
            apply_1q_gate(state_, 0, GateKind::H);
            break;
    }
}

void Simulator::show_branches() {
    if (branches_.size() == 1 && noise_ <= 0 && collapse_on_measure_) {
        state_ = branches_[0].state;
        mixed_ = false;
        return;
    }
    mixed_ = branches_.size() != 1 || noise_ > 0;
    if (!mixed_ && branches_.size() == 1) {
        state_ = branches_[0].state;
        return;
    }
    state_ = StateVector(state_.num_qubits());
    auto& shown = state_.amplitudes();
    std::fill(shown.begin(), shown.end(), Complex(0.0, 0.0));
    for (const auto& branch : branches_) {
        const auto& amps = branch.state.amplitudes();
        for (std::size_t i = 0; i < amps.size(); ++i) shown[i] += branch.weight * std::norm(amps[i]);
    }
    for (auto& amp : shown) amp = Complex(std::sqrt(std::max(0.0, amp.real())), 0.0);
}

void Simulator::reset() {
    apply_initial_state();
    step_ = 0;
    mixed_ = false;
    branched_ = uses_branches();
    approximate_ = false;
    branches_.clear();
    branch_checkpoints_.clear();
    sampled_checkpoints_.clear();
    checkpoint_bytes_ = 0;
    if (branched_) {
        const int count = trajectories();
        branches_.assign(static_cast<std::size_t>(count), Branch(state_.num_qubits()));
        for (auto& branch : branches_) {
            branch.weight = 1.0 / count;
            branch.state = state_;
        }
        show_branches();
    }
    checkpoints_.clear();
    checkpoints_.push_back(state_);
    if (branched_) branch_checkpoints_.push_back(branches_);
    sampled_checkpoints_.push_back(0);
}

void Simulator::resync_from_circuit_() {
    if (circuit_.num_qubits != state_.num_qubits()) {
        state_ = StateVector(circuit_.num_qubits);
    }
    steps_ = circuit_.steps();
    reset();
}

void Simulator::load_circuit(const Circuit& circuit) {
    circuit_ = circuit;
    resync_from_circuit_();
}

void Simulator::spoil(Branch& branch, const CircuitOp& op, std::mt19937& rng) const {
    if (noise_ <= 0 || op.kind == GateKind::Barrier || op.kind == GateKind::Measure) return;
    std::uniform_real_distribution<double> chance(0.0, 1.0);
    for (int q : gate_wires(op)) {
        if (chance(rng) >= noise_) continue;
        const int pick = static_cast<int>(rng() % 3);
        apply_gate(branch.state, pick == 0 ? GateKind::X : pick == 1 ? GateKind::Y : GateKind::Z, q);
    }
}

void Simulator::apply_step(int index) {
    if (index < 0 || index >= static_cast<int>(steps_.size())) return;
    const auto& ops = steps_[static_cast<std::size_t>(index)].ops;
    if (!branched_) {
        for (const auto& op : ops) {
            if (op.kind == GateKind::Measure && !op.if_mask)
                apply_measure(state_, op.qubit, collapse_on_measure_, rng_);
            else
                apply_op(state_, op);
        }
        return;
    }

    auto project = [](StateVector& state, int qubit, int outcome) {
        const int mask = qubit_mask(state.num_qubits(), qubit);
        auto& amps = state.amplitudes();
        for (std::size_t i = 0; i < amps.size(); ++i)
            if (((static_cast<int>(i) & mask) ? 1 : 0) != outcome) amps[i] = Complex(0.0, 0.0);
        state.renormalize();
    };
    auto record = [](Branch& branch, int qubit, int outcome) {
        branch.known |= 1 << qubit;
        if (outcome) branch.bits |= 1 << qubit;
        else branch.bits &= ~(1 << qubit);
    };

    std::size_t projected = branches_.size();
    for (const auto& op : ops) {
        if (op.kind == GateKind::Measure && !op.if_mask) projected *= 2;
    }
    if (!collapse_on_measure_ && noise_ <= 0 && projected > branch_limit()) approximate_ = true;

    std::vector<Branch> next;
    next.reserve(std::min(projected, branch_limit()));
    for (std::size_t t = 0; t < branches_.size(); ++t) {
        std::vector<Branch> live{branches_[t]};
        std::mt19937 noise_rng(noise_seed_ + 0x9e3779b9u * static_cast<std::uint32_t>(index + 1) +
                               static_cast<std::uint32_t>(t));
        for (const auto& op : ops) {
            std::vector<Branch> after;
            for (auto& branch : live) {
                if (op.kind == GateKind::Measure && !op.if_mask) {
                    const double p0 = branch.state.prob_qubit_zero(op.qubit);
                    // Splitting every answer is exact, until the live states no longer fit.
                    const bool split = !collapse_on_measure_ && noise_ <= 0 && !approximate_;
                    if (split) {
                        if (p0 > 1e-15) {
                            Branch zero = branch;
                            zero.weight *= p0;
                            project(zero.state, op.qubit, 0);
                            record(zero, op.qubit, 0);
                            after.push_back(std::move(zero));
                        }
                        if (p0 < 1 - 1e-15) {
                            Branch one = branch;
                            one.weight *= 1 - p0;
                            project(one.state, op.qubit, 1);
                            record(one, op.qubit, 1);
                            after.push_back(std::move(one));
                        }
                    } else {
                        std::mt19937& pick = collapse_on_measure_ ? rng_ : noise_rng;
                        const int outcome = std::uniform_real_distribution<double>(0.0, 1.0)(pick) < p0 ? 0 : 1;
                        project(branch.state, op.qubit, outcome);
                        record(branch, op.qubit, outcome);
                        after.push_back(std::move(branch));
                    }
                    continue;
                }
                if (op.if_mask) {
                    const bool known = (branch.known & op.if_mask) == op.if_mask;
                    const bool yes = known ? (branch.bits & op.if_mask) == (op.if_ones & op.if_mask)
                                           : true;
                    if (yes && known) {
                        CircuitOp plain = op;
                        plain.if_mask = plain.if_ones = 0;
                        apply_op(branch.state, plain);
                    } else if (!known) {
                        apply_op(branch.state, op);
                    }
                } else {
                    apply_op(branch.state, op);
                }
                spoil(branch, op, noise_rng);
                after.push_back(std::move(branch));
            }
            live = std::move(after);
        }
        for (auto& branch : live) next.push_back(std::move(branch));
    }
    branches_ = std::move(next);
    show_branches();
}

void Simulator::save_checkpoint(int step) {
    const std::size_t room = std::size_t{1} << 28;  // 256 MB of saved states
    const std::size_t cost = (branched_ ? branches_.size() : 1) * state_.size() * sizeof(Complex);
    if (checkpoint_bytes_ + cost > room && step > 0) return;
    while (static_cast<int>(checkpoints_.size()) <= step) checkpoints_.push_back(state_);
    checkpoints_[static_cast<std::size_t>(step)] = state_;
    if (branched_) {
        while (static_cast<int>(branch_checkpoints_.size()) <= step) branch_checkpoints_.push_back(branches_);
        branch_checkpoints_[static_cast<std::size_t>(step)] = branches_;
    }
    while (static_cast<int>(sampled_checkpoints_.size()) <= step) sampled_checkpoints_.push_back(0);
    sampled_checkpoints_[static_cast<std::size_t>(step)] = approximate_ ? 1 : 0;
    checkpoint_bytes_ += cost;
}

void Simulator::restore_checkpoint(int step) {
    if (step >= 0 && step < static_cast<int>(checkpoints_.size()) &&
        (!branched_ || step < static_cast<int>(branch_checkpoints_.size()))) {
        state_ = checkpoints_[static_cast<std::size_t>(step)];
        if (branched_) {
            branches_ = branch_checkpoints_[static_cast<std::size_t>(step)];
            approximate_ = step < static_cast<int>(sampled_checkpoints_.size()) &&
                           sampled_checkpoints_[static_cast<std::size_t>(step)];
            show_branches();
        } else {
            mixed_ = false;
            approximate_ = false;
        }
        return;
    }
    const int saved = step_;
    reset();
    step_ = saved;
    for (int i = 0; i < step && i < total_steps(); ++i) apply_step(i);
}

void Simulator::run_all() {
    while (step_ < total_steps()) {
        save_checkpoint(step_);
        apply_step(step_);
        ++step_;
    }
    save_checkpoint(step_);
}

void Simulator::step_forward() {
    if (step_ >= total_steps()) return;
    save_checkpoint(step_);
    apply_step(step_);
    ++step_;
    save_checkpoint(step_);
}

void Simulator::step_back() {
    if (step_ <= 0) {
        apply_initial_state();
        step_ = 0;
        return;
    }
    --step_;
    restore_checkpoint(step_);
}

std::optional<int> Simulator::highlight_column() const {
    if (steps_.empty()) return std::nullopt;
    if (step_ >= total_steps()) {
        return steps_.back().column;
    }
    return steps_[static_cast<std::size_t>(step_)].column;
}

const StateVector* Simulator::checkpoint_state(int step) const {
    if (step < 0 || step >= static_cast<int>(checkpoints_.size())) return nullptr;
    return &checkpoints_[static_cast<std::size_t>(step)];
}

std::vector<std::pair<int, int>> Simulator::sample_shots(int shots) {
    return sample_shots(shots, rng_());
}

std::vector<std::pair<int, int>> Simulator::sample_shots(int shots, std::uint32_t seed) const {
    if (shots <= 0) return {};
    if (state_.norm() < kEpsilon) throw std::runtime_error("Cannot sample an empty state");
    const auto weights = state_.probabilities();
    std::discrete_distribution<int> sample(weights.begin(), weights.end());
    std::mt19937 generator(seed);
    std::vector<int> counts(weights.size());
    for (int i = 0; i < shots; ++i) ++counts[sample(generator)];
    std::vector<std::pair<int, int>> result;
    for (std::size_t i = 0; i < counts.size(); ++i) {
        if (counts[i]) result.emplace_back(i, counts[i]);
    }
    std::stable_sort(result.begin(), result.end(),
                     [](const auto& a, const auto& b) { return a.second > b.second; });
    return result;
}

void apply_op(StateVector& state, const CircuitOp& op) {
    if (!op.if_mask) {
        apply_gate(state, op.kind, op.qubit, op.qubit2, op.qubit3, op.param1, op.param2, op.param3);
        return;
    }
    int mask = 0, ones = 0;
    for (int q = 0; q < state.num_qubits(); ++q) {
        if (op.if_mask >> q & 1) mask |= qubit_mask(state.num_qubits(), q);
        if (op.if_mask & op.if_ones & (1 << q)) ones |= qubit_mask(state.num_qubits(), q);
    }
    const auto before = state.amplitudes();
    apply_gate(state, op.kind, op.qubit, op.qubit2, op.qubit3, op.param1, op.param2, op.param3);
    for (std::size_t i = 0; i < before.size(); ++i)
        if ((static_cast<int>(i) & mask) != ones) state.amplitudes()[i] = before[i];
}

QubitView compute_qubit_view(const StateVector& state, int qubit) {
    QubitView view{};
    const int mask = qubit_mask(state.num_qubits(), qubit);
    const auto& amps = state.amplitudes();
    Complex rho01(0.0, 0.0);

    for (std::size_t i = 0; i < amps.size(); ++i) {
        if ((static_cast<int>(i) & mask) == 0) {
            view.prob_zero += std::norm(amps[i]);
            rho01 += amps[i] * std::conj(amps[static_cast<std::size_t>(i | static_cast<std::size_t>(mask))]);
        }
    }
    view.prob_one = 1.0 - view.prob_zero;
    view.bloch_x = 2.0 * rho01.real();
    view.bloch_y = -2.0 * rho01.imag();
    view.bloch_z = view.prob_zero - view.prob_one;
    return view;
}

QubitView Simulator::qubit_view(int qubit) const {
    if (!mixed_) return compute_qubit_view(state_, qubit);
    QubitView view{};
    Complex rho01(0.0, 0.0);
    const int mask = qubit_mask(state_.num_qubits(), qubit);
    for (const auto& branch : branches_) {
        const auto& amps = branch.state.amplitudes();
        for (std::size_t i = 0; i < amps.size(); ++i) {
            if ((static_cast<int>(i) & mask) != 0) continue;
            view.prob_zero += branch.weight * std::norm(amps[i]);
            rho01 += branch.weight * amps[i] * std::conj(amps[i | static_cast<std::size_t>(mask)]);
        }
    }
    view.prob_one = 1.0 - view.prob_zero;
    view.bloch_x = 2.0 * rho01.real();
    view.bloch_y = -2.0 * rho01.imag();
    view.bloch_z = view.prob_zero - view.prob_one;
    return view;
}

std::vector<QubitView> Simulator::qubit_views() const {
    std::vector<QubitView> views(static_cast<std::size_t>(num_qubits()));
    for (int q = 0; q < num_qubits(); ++q) {
        views[static_cast<std::size_t>(q)] = qubit_view(q);
    }
    return views;
}

std::vector<std::pair<int, double>> Simulator::nonzero_probabilities(double threshold) const {
    std::vector<std::pair<int, double>> result;
    const auto probs = state_.probabilities();
    for (std::size_t i = 0; i < probs.size(); ++i) {
        if (probs[i] >= threshold) {
            result.emplace_back(static_cast<int>(i), probs[i]);
        }
    }
    std::sort(result.begin(), result.end(),
              [](const auto& a, const auto& b) { return a.second > b.second; });
    return result;
}

void Simulator::push_history(const Circuit& circuit) {
    undo_stack_.push_back(circuit_);
    circuit_ = circuit;
    if (undo_stack_.size() > kMaxUndo) {
        undo_stack_.erase(undo_stack_.begin());
    }
    redo_stack_.clear();
}

bool Simulator::undo(Circuit& circuit) {
    if (undo_stack_.empty()) return false;
    redo_stack_.push_back(circuit_);
    circuit_ = undo_stack_.back();
    undo_stack_.pop_back();
    circuit = circuit_;
    resync_from_circuit_();
    return true;
}

bool Simulator::redo(Circuit& circuit) {
    if (redo_stack_.empty()) return false;
    undo_stack_.push_back(circuit_);
    circuit_ = redo_stack_.back();
    redo_stack_.pop_back();
    circuit = circuit_;
    resync_from_circuit_();
    return true;
}

void Simulator::clear_history() {
    undo_stack_.clear();
    redo_stack_.clear();
}

}  // namespace qsim
