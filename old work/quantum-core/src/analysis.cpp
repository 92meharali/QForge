#include "qsim/analysis.hpp"
#include "qsim/gates.hpp"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <numbers>
#include <sstream>
#include <stdexcept>

namespace qsim {

double entanglement_entropy(const QubitView& q) {
    const double radius = std::hypot(q.bloch_x, q.bloch_y, q.bloch_z);
    const double p = 0.5 * (1 - std::min(1.0, radius));
    if (p <= kEpsilon) return 0;
    return -p * std::log2(p) - (1 - p) * std::log2(1 - p);
}

double fidelity(const StateVector& a, const StateVector& b) {
    if (a.size() != b.size()) throw std::invalid_argument("Mismatched register sizes");
    Complex overlap{};
    for (std::size_t i = 0; i < a.size(); ++i) overlap += std::conj(a.amplitudes()[i]) * b.amplitudes()[i];
    return std::clamp(std::norm(overlap), 0.0, 1.0);
}

std::vector<SweepPoint> sweep_rotation(const Circuit& circuit, InitialStatePreset initial, int gate_id,
                                       int readout_qubit) {
    const auto gates = circuit.ordered_gates();
    const auto target =
        std::find_if(gates.begin(), gates.end(), [gate_id](const auto& op) { return op.id == gate_id; });
    if (target == gates.end() || !gate_info(target->kind).is_parametric)
        throw std::invalid_argument("Select a rotation or U gate");
    if (readout_qubit < 0 || readout_qubit >= circuit.num_qubits)
        throw std::out_of_range("Invalid readout qubit");

    Simulator preparation(circuit.num_qubits);
    preparation.set_initial_state(initial);
    preparation.reset();
    auto prefix = preparation.state();
    auto execute = [](StateVector& state, const CircuitOp& op, double theta) {
        apply_gate(state, op.kind, op.qubit, op.qubit2, op.qubit3, theta, op.param2, op.param3);
    };
    for (auto it = gates.begin(); it != target; ++it) execute(prefix, *it, it->param1);

    std::vector<SweepPoint> result;
    for (int i = -32; i <= 32; ++i) {
        const double theta = i * std::numbers::pi / 16;
        auto state = prefix;
        execute(state, *target, theta);
        for (auto it = target + 1; it != gates.end(); ++it) execute(state, *it, it->param1);
        result.push_back({theta, std::clamp(1 - state.prob_qubit_zero(readout_qubit), 0.0, 1.0)});
    }
    return result;
}

std::string state_csv(const StateVector& state, const std::vector<std::pair<int, int>>& histogram) {
    std::vector<int> counts(state.size());
    for (auto [index, count] : histogram) counts.at(index) = count;
    std::ostringstream out;
    out << std::setprecision(17) << "basis,real,imaginary,probability,count\n";
    for (std::size_t i = 0; i < state.size(); ++i) {
        const Complex amp = state.amplitudes()[i];
        out << basis_label(i, state.num_qubits()) << ',' << amp.real() << ',' << amp.imag() << ','
            << std::norm(amp) << ',';
        if (!histogram.empty()) out << counts[i];
        out << '\n';
    }
    return out.str();
}

std::string sweep_csv(const std::vector<SweepPoint>& points, int readout_qubit) {
    std::ostringstream out;
    out << std::setprecision(17) << "angle_rad,probability_q" << readout_qubit << "_one\n";
    for (const auto& p : points) out << p.angle << ',' << p.probability_one << '\n';
    return out.str();
}

}  // namespace qsim
