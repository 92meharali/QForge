#pragma once

#include "qsim/circuit.hpp"
#include "qsim/state_vector.hpp"
#include "qsim/types.hpp"

#include <cstdint>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace qsim {

struct QubitView {
    double prob_zero = 0.0;
    double prob_one = 0.0;
    double bloch_x = 0.0;
    double bloch_y = 0.0;
    double bloch_z = 1.0;
};

/// Applies one gate of a circuit. A condition acts like a control on the measured qubits, which gives the same
/// chances as measuring first, because condition_problem() keeps those qubits unchanged after their measurement.
void apply_op(StateVector& state, const CircuitOp& op);

QubitView compute_qubit_view(const StateVector& state, int qubit);

class Simulator {
public:
    explicit Simulator(int num_qubits);

    int num_qubits() const { return state_.num_qubits(); }
    const StateVector& state() const { return state_; }
    StateVector& state() { return state_; }

    void reset();
    void load_circuit(const Circuit& circuit);

    void set_initial_state(InitialStatePreset preset);
    InitialStatePreset initial_state() const { return initial_preset_; }
    void set_collapse_on_measure(bool collapse);
    bool collapse_on_measure() const { return collapse_on_measure_; }
    /// Chance, from 0 to 1, that a gate puts an X, Y or Z error on each qubit it touches.
    void set_noise(double probability);
    double noise() const { return noise_; }
    void set_noise_seed(std::uint32_t seed);

    /// The shown chances are an average, so phases and amplitudes are not one state.
    bool mixed() const { return mixed_; }
    /// Too many measurement paths to keep exactly, so later measurements were sampled.
    bool approximate() const { return approximate_; }
    QubitView qubit_view(int qubit) const;

    /// The circuit as it was last loaded or committed
    const Circuit& circuit() const { return circuit_; }

    /// Run all gates from current step to end (or full circuit on reset)
    void run_all();
    void step_forward();
    void step_back();

    int current_step() const { return step_; }
    int total_steps() const { return static_cast<int>(steps_.size()); }
    bool at_end() const { return step_ >= total_steps(); }

    std::vector<QubitView> qubit_views() const;
    std::vector<std::pair<int, double>> nonzero_probabilities(double threshold = 0.001) const;

    /// Column to highlight during step-through (next gate, or last gate when finished)
    std::optional<int> highlight_column() const;
    /// State snapshot saved before/after each step (0 = initial)
    const StateVector* checkpoint_state(int step) const;

    /// Sample measurement outcomes from the current state (circuit should be fully run)
    std::vector<std::pair<int, int>> sample_shots(int shots);

    std::vector<std::pair<int, int>> sample_shots(int shots, std::uint32_t seed) const;

    /// History for undo during editing (not simulation steps)
    void push_history(const Circuit& circuit);
    bool undo(Circuit& circuit);
    bool redo(Circuit& circuit);
    bool can_undo() const { return !undo_stack_.empty(); }
    bool can_redo() const { return !redo_stack_.empty(); }
    void clear_history();

private:
    struct Branch {
        double weight = 1;
        StateVector state;
        int bits = 0;   // recorded measurement, bit q is qubit q
        int known = 0;  // which of those bits have been recorded
        Branch(int qubits) : state(qubits) {}
    };

    void apply_step(int index);
    void apply_initial_state();
    void save_checkpoint(int step);
    void restore_checkpoint(int step);
    void resync_from_circuit_();
    void show_branches();
    bool uses_branches() const;
    int trajectories() const;
    std::size_t branch_limit() const;
    void spoil(Branch& branch, const CircuitOp& op, std::mt19937& rng) const;

    StateVector state_;
    Circuit circuit_;
    std::vector<Step> steps_;
    int step_ = 0;
    InitialStatePreset initial_preset_ = InitialStatePreset::AllZero;
    bool collapse_on_measure_ = false;
    double noise_ = 0;
    std::uint32_t noise_seed_ = 1;
    bool mixed_ = false;
    bool branched_ = false;
    bool approximate_ = false;
    mutable std::mt19937 rng_{std::random_device{}()};

    std::vector<Branch> branches_;
    std::vector<StateVector> checkpoints_;
    std::vector<std::vector<Branch>> branch_checkpoints_;
    std::vector<char> sampled_checkpoints_;
    std::size_t checkpoint_bytes_ = 0;
    std::vector<Circuit> undo_stack_;
    std::vector<Circuit> redo_stack_;
    static constexpr int kMaxUndo = 48;
};

}  // namespace qsim
