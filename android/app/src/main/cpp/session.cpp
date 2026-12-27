#include "session.hpp"

#include "qsim/gates.hpp"
#include "qsim/json_io.hpp"
#include "qsim/qasm_io.hpp"
#include "qsim/types.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <complex>
#include <sstream>
#include <stdexcept>

namespace qforge {
namespace {

constexpr double kPi = 3.14159265358979323846;

qsim::GateKind gate_from_string(const std::string& s) {
    if (s == "I") return qsim::GateKind::I;
    if (s == "H") return qsim::GateKind::H;
    if (s == "X") return qsim::GateKind::X;
    if (s == "Y") return qsim::GateKind::Y;
    if (s == "Z") return qsim::GateKind::Z;
    if (s == "S") return qsim::GateKind::S;
    if (s == "T") return qsim::GateKind::T;
    if (s == "Sdg" || s == "S+") return qsim::GateKind::Sdg;
    if (s == "Tdg" || s == "T+") return qsim::GateKind::Tdg;
    if (s == "Rx") return qsim::GateKind::Rx;
    if (s == "Ry") return qsim::GateKind::Ry;
    if (s == "Rz") return qsim::GateKind::Rz;
    if (s == "U") return qsim::GateKind::U;
    if (s == "CNOT" || s == "CX") return qsim::GateKind::CNOT;
    if (s == "CZ") return qsim::GateKind::CZ;
    if (s == "SWAP" || s == "SW") return qsim::GateKind::SWAP;
    if (s == "CCX") return qsim::GateKind::CCX;
    if (s == "CRx") return qsim::GateKind::CRx;
    if (s == "CRy") return qsim::GateKind::CRy;
    if (s == "CRz") return qsim::GateKind::CRz;
    if (s == "Barrier" || s == "BAR" || s == "||") return qsim::GateKind::Barrier;
    if (s == "Measure" || s == "M") return qsim::GateKind::Measure;
    throw std::invalid_argument("unknown gate kind: " + s);
}

qsim::InitialStatePreset preset_from_string(const std::string& s) {
    if (s == "AllZero" || s == "all_zero" || s == "0") return qsim::InitialStatePreset::AllZero;
    if (s == "AllOne" || s == "all_one" || s == "1") return qsim::InitialStatePreset::AllOne;
    if (s == "Q0Plus" || s == "q0_plus" || s == "+") return qsim::InitialStatePreset::Q0Plus;
    throw std::invalid_argument("unknown initial state: " + s);
}

const char* preset_to_string(qsim::InitialStatePreset p) {
    switch (p) {
        case qsim::InitialStatePreset::AllOne:
            return "AllOne";
        case qsim::InitialStatePreset::Q0Plus:
            return "Q0Plus";
        case qsim::InitialStatePreset::AllZero:
        default:
            return "AllZero";
    }
}

nlohmann::json op_to_json(const qsim::CircuitOp& op) {
    nlohmann::json j;
    j["id"] = op.id;
    j["kind"] = qsim::gate_info(op.kind).symbol;
    j["name"] = qsim::gate_info(op.kind).name;
    j["column"] = op.column;
    j["qubit"] = op.qubit;
    j["qubit2"] = op.qubit2;
    j["qubit3"] = op.qubit3;
    j["param1"] = op.param1;
    j["param2"] = op.param2;
    j["param3"] = op.param3;
    j["numQubits"] = qsim::gate_info(op.kind).num_qubits;
    j["parametric"] = qsim::gate_info(op.kind).is_parametric;
    return j;
}

nlohmann::json history_to_json(const OptHistory& h) {
    nlohmann::json j;
    j["energy"] = h.energy;
    j["bestParams"] = h.best_params;
    j["energies"] = h.energies;
    j["params"] = h.params;
    j["message"] = h.message;
    return j;
}

std::vector<PauliTerm> h2_terms() {
    // Textbook H2 (STO-3G, ~0.74 Å) in the computational basis.
    return {
        {"II", -0.4804},
        {"ZI", 0.3435},
        {"IZ", -0.4347},
        {"ZZ", 0.5716},
        {"XX", 0.0910},
        {"YY", 0.0910},
    };
}

std::vector<PauliTerm> ising_terms(int n, double j = 1.0, double h = 0.5) {
    std::vector<PauliTerm> terms;
    for (int i = 0; i < n - 1; ++i) {
        std::string p(static_cast<std::size_t>(n), 'I');
        p[static_cast<std::size_t>(i)] = 'Z';
        p[static_cast<std::size_t>(i + 1)] = 'Z';
        terms.push_back({p, j});
    }
    for (int i = 0; i < n; ++i) {
        std::string p(static_cast<std::size_t>(n), 'I');
        p[static_cast<std::size_t>(i)] = 'X';
        terms.push_back({p, h});
    }
    return terms;
}

std::vector<PauliTerm> heisenberg_terms(int n) {
    std::vector<PauliTerm> terms;
    for (int i = 0; i < n - 1; ++i) {
        for (char pauli : {'X', 'Y', 'Z'}) {
            std::string p(static_cast<std::size_t>(n), 'I');
            p[static_cast<std::size_t>(i)] = pauli;
            p[static_cast<std::size_t>(i + 1)] = pauli;
            terms.push_back({p, 1.0});
        }
    }
    return terms;
}

std::vector<PauliTerm> maxcut_terms(int n, const std::vector<std::pair<int, int>>& edges) {
    std::vector<PauliTerm> terms;
    for (const auto& [a, b] : edges) {
        if (a < 0 || b < 0 || a >= n || b >= n || a == b) {
            throw std::invalid_argument("invalid QAOA edge");
        }
        std::string p(static_cast<std::size_t>(n), 'I');
        p[static_cast<std::size_t>(a)] = 'Z';
        p[static_cast<std::size_t>(b)] = 'Z';
        // MaxCut: 0.5 * (I - Z_i Z_j)  →  energy of -0.5 Z_i Z_j (drop constant)
        terms.push_back({p, -0.5});
    }
    return terms;
}

void apply_pauli_char(qsim::StateVector& state, int qubit, char p) {
    switch (p) {
        case 'I':
            break;
        case 'X':
            qsim::apply_1q_gate(state, qubit, qsim::GateKind::X);
            break;
        case 'Y':
            qsim::apply_1q_gate(state, qubit, qsim::GateKind::Y);
            break;
        case 'Z':
            qsim::apply_1q_gate(state, qubit, qsim::GateKind::Z);
            break;
        default:
            throw std::invalid_argument(std::string("invalid Pauli character: ") + p);
    }
}

std::string emit_qiskit(const qsim::Circuit& circuit) {
    std::ostringstream out;
    out << "from qiskit import QuantumCircuit\n\n";
    out << "qc = QuantumCircuit(" << circuit.num_qubits << ")\n";
    for (const auto& op : circuit.ordered_gates()) {
        switch (op.kind) {
            case qsim::GateKind::I:
                out << "qc.id(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::H:
                out << "qc.h(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::X:
                out << "qc.x(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Y:
                out << "qc.y(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Z:
                out << "qc.z(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::S:
                out << "qc.s(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::T:
                out << "qc.t(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Sdg:
                out << "qc.sdg(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Tdg:
                out << "qc.tdg(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Rx:
                out << "qc.rx(" << op.param1 << ", " << op.qubit << ")\n";
                break;
            case qsim::GateKind::Ry:
                out << "qc.ry(" << op.param1 << ", " << op.qubit << ")\n";
                break;
            case qsim::GateKind::Rz:
                out << "qc.rz(" << op.param1 << ", " << op.qubit << ")\n";
                break;
            case qsim::GateKind::U:
                out << "qc.u(" << op.param1 << ", " << op.param2 << ", " << op.param3 << ", "
                    << op.qubit << ")\n";
                break;
            case qsim::GateKind::CNOT:
                out << "qc.cx(" << op.qubit << ", " << op.qubit2 << ")\n";
                break;
            case qsim::GateKind::CZ:
                out << "qc.cz(" << op.qubit << ", " << op.qubit2 << ")\n";
                break;
            case qsim::GateKind::SWAP:
                out << "qc.swap(" << op.qubit << ", " << op.qubit2 << ")\n";
                break;
            case qsim::GateKind::CCX:
                out << "qc.ccx(" << op.qubit << ", " << op.qubit2 << ", " << op.qubit3 << ")\n";
                break;
            case qsim::GateKind::CRx:
                out << "qc.crx(" << op.param1 << ", " << op.qubit << ", " << op.qubit2 << ")\n";
                break;
            case qsim::GateKind::CRy:
                out << "qc.cry(" << op.param1 << ", " << op.qubit << ", " << op.qubit2 << ")\n";
                break;
            case qsim::GateKind::CRz:
                out << "qc.crz(" << op.param1 << ", " << op.qubit << ", " << op.qubit2 << ")\n";
                break;
            case qsim::GateKind::Barrier:
                out << "qc.barrier(" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Measure:
                out << "qc.measure(" << op.qubit << ", " << op.qubit << ")\n";
                break;
        }
    }
    return out.str();
}

std::string emit_pennylane(const qsim::Circuit& circuit) {
    std::ostringstream out;
    out << "import pennylane as qml\n\n";
    out << "def circuit():\n";
    const auto gates = circuit.ordered_gates();
    if (gates.empty()) {
        out << "    pass\n";
        return out.str();
    }
    for (const auto& op : gates) {
        out << "    ";
        switch (op.kind) {
            case qsim::GateKind::I:
                out << "qml.Identity(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::H:
                out << "qml.Hadamard(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::X:
                out << "qml.PauliX(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Y:
                out << "qml.PauliY(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Z:
                out << "qml.PauliZ(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::S:
                out << "qml.S(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::T:
                out << "qml.T(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Sdg:
                out << "qml.adjoint(qml.S)(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Tdg:
                out << "qml.adjoint(qml.T)(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Rx:
                out << "qml.RX(" << op.param1 << ", wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Ry:
                out << "qml.RY(" << op.param1 << ", wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Rz:
                out << "qml.RZ(" << op.param1 << ", wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::U:
                out << "qml.U3(" << op.param1 << ", " << op.param2 << ", " << op.param3
                    << ", wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::CNOT:
                out << "qml.CNOT(wires=[" << op.qubit << ", " << op.qubit2 << "])\n";
                break;
            case qsim::GateKind::CZ:
                out << "qml.CZ(wires=[" << op.qubit << ", " << op.qubit2 << "])\n";
                break;
            case qsim::GateKind::SWAP:
                out << "qml.SWAP(wires=[" << op.qubit << ", " << op.qubit2 << "])\n";
                break;
            case qsim::GateKind::CCX:
                out << "qml.Toffoli(wires=[" << op.qubit << ", " << op.qubit2 << ", " << op.qubit3
                    << "])\n";
                break;
            case qsim::GateKind::CRx:
                out << "qml.CRX(" << op.param1 << ", wires=[" << op.qubit << ", " << op.qubit2
                    << "])\n";
                break;
            case qsim::GateKind::CRy:
                out << "qml.CRY(" << op.param1 << ", wires=[" << op.qubit << ", " << op.qubit2
                    << "])\n";
                break;
            case qsim::GateKind::CRz:
                out << "qml.CRZ(" << op.param1 << ", wires=[" << op.qubit << ", " << op.qubit2
                    << "])\n";
                break;
            case qsim::GateKind::Barrier:
                out << "qml.Barrier(wires=" << op.qubit << ")\n";
                break;
            case qsim::GateKind::Measure:
                out << "qml.measure(" << op.qubit << ")\n";
                break;
        }
    }
    return out.str();
}

}  // namespace

Session::Session() : simulator_(2) {
    circuit_.num_qubits = 2;
    vqe_.terms = h2_terms();
    qaoa_.edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
    sync_simulator(false);
}

std::string Session::version() const {
    return "qforge-session/1 circuit+sim+json+qasm+vqe+qaoa arm64-v8a";
}

void Session::assign_ids() {
    next_op_id_ = 1;
    for (auto& op : circuit_.ops) {
        op.id = next_op_id_++;
    }
}

void Session::sync_simulator(bool run_if_auto) {
    simulator_.set_initial_state(initial_preset_);
    simulator_.set_collapse_on_measure(collapse_on_measure_);
    simulator_.load_circuit(circuit_);
    if (run_if_auto && auto_run_) {
        simulator_.run_all();
    }
}

void Session::commit_edit() {
    simulator_.push_history(circuit_);
    sync_simulator();
}

void Session::set_num_qubits(int n) {
    n = std::clamp(n, kMinQubits, kMaxQubits);
    if (n == circuit_.num_qubits) return;
    circuit_.num_qubits = n;
    circuit_.ops.erase(std::remove_if(circuit_.ops.begin(), circuit_.ops.end(),
                                      [n](const qsim::CircuitOp& op) {
                                          auto ok = [n](int q) { return q < 0 || q < n; };
                                          return !ok(op.qubit) || !ok(op.qubit2) || !ok(op.qubit3);
                                      }),
                       circuit_.ops.end());
    simulator_ = qsim::Simulator(n);
    simulator_.clear_history();
    sync_simulator();
}

int Session::add_gate(const std::string& kind, int column, int qubit, int qubit2, int qubit3,
                      double param1, double param2, double param3) {
    if (column < 0) throw std::invalid_argument("column must be >= 0");
    qsim::CircuitOp op;
    op.kind = gate_from_string(kind);
    op.column = column;
    op.qubit = qubit;
    op.qubit2 = qubit2;
    op.qubit3 = qubit3;
    op.param1 = param1;
    op.param2 = param2;
    op.param3 = param3;
    op.id = next_op_id_++;
    const auto& info = qsim::gate_info(op.kind);
    if (op.qubit < 0 || op.qubit >= circuit_.num_qubits) {
        throw std::invalid_argument("qubit out of range");
    }
    if (info.num_qubits >= 2 && (op.qubit2 < 0 || op.qubit2 >= circuit_.num_qubits)) {
        throw std::invalid_argument("qubit2 out of range");
    }
    if (info.num_qubits >= 3 && (op.qubit3 < 0 || op.qubit3 >= circuit_.num_qubits)) {
        throw std::invalid_argument("qubit3 out of range");
    }
    if (circuit_.op_at(qubit, column)) {
        throw std::invalid_argument("cell already occupied");
    }
    circuit_.add_op(op);
    commit_edit();
    return op.id;
}

bool Session::remove_gate(int id) {
    if (!circuit_.remove_op(id)) return false;
    commit_edit();
    return true;
}

void Session::clear_circuit() {
    circuit_.clear();
    description_.clear();
    commit_edit();
}

void Session::set_gate_params(int id, double param1, double param2, double param3) {
    bool found = false;
    for (auto& op : circuit_.ops) {
        if (op.id == id) {
            op.param1 = param1;
            op.param2 = param2;
            op.param3 = param3;
            found = true;
            break;
        }
    }
    if (!found) throw std::invalid_argument("no gate with that id");
    commit_edit();
}

bool Session::undo() {
    qsim::Circuit c = circuit_;
    if (!simulator_.undo(c)) return false;
    circuit_ = c;
    sync_simulator();
    return true;
}

bool Session::redo() {
    qsim::Circuit c = circuit_;
    if (!simulator_.redo(c)) return false;
    circuit_ = c;
    sync_simulator();
    return true;
}

std::string Session::circuit_json() const {
    nlohmann::json j = nlohmann::json::parse(qsim::circuit_to_json(circuit_, description_, category_));
    nlohmann::json ops = nlohmann::json::array();
    for (const auto& op : circuit_.ops) {
        ops.push_back(op_to_json(op));
    }
    j["operationsDetailed"] = ops;
    j["gateCount"] = circuit_.gate_count();
    j["depth"] = circuit_.depth();
    j["numColumns"] = circuit_.num_columns();
    return j.dump();
}

void Session::import_circuit_json(const std::string& json) {
    import_json(json);
}

std::string Session::gates_catalog_json() const {
    nlohmann::json arr = nlohmann::json::array();
    for (int i = 0; i <= static_cast<int>(qsim::GateKind::Measure); ++i) {
        const auto kind = static_cast<qsim::GateKind>(i);
        const auto& info = qsim::gate_info(kind);
        arr.push_back({
            {"kind", info.symbol},
            {"name", info.name},
            {"tooltip", info.tooltip},
            {"numQubits", info.num_qubits},
            {"parametric", info.is_parametric},
        });
    }
    return arr.dump();
}

void Session::set_initial_state(const std::string& preset) {
    initial_preset_ = preset_from_string(preset);
    sync_simulator();
}

std::string Session::initial_state() const {
    return preset_to_string(initial_preset_);
}

void Session::set_collapse_on_measure(bool collapse) {
    collapse_on_measure_ = collapse;
    sync_simulator();
}

void Session::run() {
    simulator_.run_all();
}

void Session::step_forward() {
    simulator_.step_forward();
}

void Session::step_back() {
    simulator_.step_back();
}

void Session::reset() {
    simulator_.set_initial_state(initial_preset_);
    simulator_.set_collapse_on_measure(collapse_on_measure_);
    simulator_.load_circuit(circuit_);
}

void Session::set_step(int step) {
    if (step < 0) step = 0;
    reset();
    const int target = std::min(step, simulator_.total_steps());
    while (simulator_.current_step() < target) {
        simulator_.step_forward();
    }
}

int Session::highlight_column() const {
    const auto col = simulator_.highlight_column();
    return col.has_value() ? *col : -1;
}

std::string Session::state_json(double threshold) const {
    const auto& state = simulator_.state();
    nlohmann::json j;
    j["numQubits"] = state.num_qubits();
    j["currentStep"] = simulator_.current_step();
    j["totalSteps"] = simulator_.total_steps();
    j["highlightColumn"] = highlight_column();
    nlohmann::json amps = nlohmann::json::array();
    const auto& raw = state.amplitudes();
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const double p = std::norm(raw[i]);
        if (p < threshold) continue;
        nlohmann::json a;
        a["index"] = static_cast<int>(i);
        a["label"] = qsim::basis_label(static_cast<int>(i), state.num_qubits());
        a["re"] = raw[i].real();
        a["im"] = raw[i].imag();
        a["probability"] = p;
        a["phase"] = std::arg(raw[i]);
        amps.push_back(std::move(a));
    }
    j["amplitudes"] = std::move(amps);
    return j.dump();
}

std::string Session::qubit_views_json() const {
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& v : simulator_.qubit_views()) {
        arr.push_back({
            {"probZero", v.prob_zero},
            {"probOne", v.prob_one},
            {"blochX", v.bloch_x},
            {"blochY", v.bloch_y},
            {"blochZ", v.bloch_z},
        });
    }
    return arr.dump();
}

std::string Session::sample_shots_json(int shots) {
    nlohmann::json arr = nlohmann::json::array();
    const int n = simulator_.num_qubits();
    for (const auto& [index, count] : simulator_.sample_shots(shots)) {
        arr.push_back({
            {"index", index},
            {"label", qsim::basis_label(index, n)},
            {"count", count},
        });
    }
    return arr.dump();
}

std::string Session::sweep_param_json(int op_id, double start, double end, int steps) {
    if (steps < 2) throw std::invalid_argument("sweep needs at least 2 steps");
    qsim::CircuitOp* target = nullptr;
    for (auto& op : circuit_.ops) {
        if (op.id == op_id) {
            target = &op;
            break;
        }
    }
    if (!target) throw std::invalid_argument("no gate with that id");
    const double saved = target->param1;
    nlohmann::json arr = nlohmann::json::array();
    for (int i = 0; i < steps; ++i) {
        const double t = start + (end - start) * static_cast<double>(i) / static_cast<double>(steps - 1);
        target->param1 = t;
        qsim::Simulator sim(circuit_.num_qubits);
        sim.set_initial_state(initial_preset_);
        sim.load_circuit(circuit_);
        sim.run_all();
        nlohmann::json point;
        point["angle"] = t;
        point["probabilities"] = nlohmann::json::array();
        for (const auto& [idx, p] : sim.nonzero_probabilities(1e-6)) {
            point["probabilities"].push_back({
                {"index", idx},
                {"label", qsim::basis_label(idx, circuit_.num_qubits)},
                {"probability", p},
            });
        }
        arr.push_back(std::move(point));
    }
    target->param1 = saved;
    sync_simulator();
    return arr.dump();
}

std::string Session::export_json() const {
    return qsim::circuit_to_json(circuit_, description_, category_);
}

void Session::import_json(const std::string& json) {
    auto doc = qsim::circuit_document_from_json(json);
    doc.circuit.num_qubits = std::clamp(doc.circuit.num_qubits, kMinQubits, kMaxQubits);
    circuit_ = std::move(doc.circuit);
    description_ = doc.description;
    category_ = doc.category;
    assign_ids();
    simulator_ = qsim::Simulator(circuit_.num_qubits);
    simulator_.clear_history();
    sync_simulator();
}

std::string Session::export_qasm() const {
    return qsim::circuit_to_qasm(circuit_);
}

void Session::import_qasm(const std::string& qasm) {
    auto loaded = qsim::circuit_from_qasm(qasm);
    loaded.num_qubits = std::clamp(loaded.num_qubits, kMinQubits, kMaxQubits);
    circuit_ = std::move(loaded);
    description_ = "Imported OpenQASM";
    assign_ids();
    simulator_ = qsim::Simulator(circuit_.num_qubits);
    simulator_.clear_history();
    sync_simulator();
}

int Session::qasm_unsupported_count() const {
    return qsim::count_unsupported_qasm_gates(circuit_);
}

std::string Session::export_code(const std::string& dialect) const {
    if (dialect == "qiskit" || dialect == "Qiskit") return emit_qiskit(circuit_);
    if (dialect == "pennylane" || dialect == "PennyLane") return emit_pennylane(circuit_);
    throw std::invalid_argument("code dialect must be qiskit or pennylane");
}

double Session::pauli_expectation(const qsim::StateVector& state, const PauliTerm& term) const {
    if (static_cast<int>(term.pauli.size()) != state.num_qubits()) {
        throw std::invalid_argument("Pauli string length must match qubit count");
    }
    qsim::StateVector evolved = state;
    for (int q = 0; q < state.num_qubits(); ++q) {
        apply_pauli_char(evolved, q, term.pauli[static_cast<std::size_t>(q)]);
    }
    const auto& psi = state.amplitudes();
    const auto& phi = evolved.amplitudes();
    qsim::Complex acc(0.0, 0.0);
    for (std::size_t i = 0; i < psi.size(); ++i) {
        acc += std::conj(psi[i]) * phi[i];
    }
    return acc.real() * term.coeff;
}

double Session::hamiltonian_energy(const qsim::StateVector& state,
                                   const std::vector<PauliTerm>& terms) const {
    double e = 0.0;
    for (const auto& term : terms) {
        e += pauli_expectation(state, term);
    }
    return e;
}

qsim::Circuit Session::vqe_ansatz(const std::vector<double>& params) const {
    const int n = static_cast<int>(vqe_.terms.empty() ? 2 : vqe_.terms.front().pauli.size());
    qsim::Circuit c;
    c.num_qubits = n;
    const int layers = std::max(1, vqe_.layers);
    const int per_layer = n;
    if (static_cast<int>(params.size()) < layers * per_layer) {
        throw std::invalid_argument("not enough VQE parameters");
    }
    int col = 0;
    int id = 1;
    int p = 0;
    for (int layer = 0; layer < layers; ++layer) {
        for (int q = 0; q < n; ++q) {
            c.add_op({qsim::GateKind::Ry, col, q, -1, -1, params[static_cast<std::size_t>(p++)], 0, 0,
                      id++});
        }
        ++col;
        for (int q = 0; q < n - 1; ++q) {
            c.add_op({qsim::GateKind::CNOT, col, q, q + 1, -1, 0, 0, 0, id++});
        }
        ++col;
    }
    return c;
}

qsim::Circuit Session::qaoa_circuit(const std::vector<double>& params) const {
    const int n = qaoa_.qubits;
    const int p_layers = std::max(1, qaoa_.layers);
    if (static_cast<int>(params.size()) < 2 * p_layers) {
        throw std::invalid_argument("not enough QAOA parameters");
    }
    qsim::Circuit c;
    c.num_qubits = n;
    int col = 0;
    int id = 1;
    for (int q = 0; q < n; ++q) {
        c.add_op({qsim::GateKind::H, col, q, -1, -1, 0, 0, 0, id++});
    }
    ++col;
    for (int layer = 0; layer < p_layers; ++layer) {
        const double gamma = params[static_cast<std::size_t>(2 * layer)];
        const double beta = params[static_cast<std::size_t>(2 * layer + 1)];
        for (const auto& [a, b] : qaoa_.edges) {
            c.add_op({qsim::GateKind::CNOT, col, a, b, -1, 0, 0, 0, id++});
            ++col;
            c.add_op({qsim::GateKind::Rz, col, b, -1, -1, 2.0 * gamma, 0, 0, id++});
            ++col;
            c.add_op({qsim::GateKind::CNOT, col, a, b, -1, 0, 0, 0, id++});
            ++col;
        }
        for (int q = 0; q < n; ++q) {
            c.add_op({qsim::GateKind::Rx, col, q, -1, -1, 2.0 * beta, 0, 0, id++});
        }
        ++col;
    }
    return c;
}

OptHistory Session::optimize_params(std::vector<double> params, int max_iters,
                                    const std::string& optimizer, double step_size,
                                    const std::function<double(const std::vector<double>&)>& energy_fn) {
    if (max_iters < 1) max_iters = 1;
    OptHistory hist;
    auto eval = [&](const std::vector<double>& p) {
        const double e = energy_fn(p);
        hist.energies.push_back(e);
        hist.params.push_back(p);
        return e;
    };
    double best = eval(params);
    hist.best_params = params;
    hist.energy = best;

    const std::string opt = optimizer;
    for (int iter = 0; iter < max_iters; ++iter) {
        if (opt == "coordinate") {
            for (std::size_t i = 0; i < params.size(); ++i) {
                const double orig = params[i];
                params[i] = orig + step_size;
                const double up = energy_fn(params);
                params[i] = orig - step_size;
                const double down = energy_fn(params);
                params[i] = orig;
                if (up < best && up <= down) {
                    params[i] = orig + step_size;
                    best = up;
                } else if (down < best) {
                    params[i] = orig - step_size;
                    best = down;
                }
            }
            eval(params);
        } else {
            // parameter-shift (Ry/Rx-style) + gradient descent
            std::vector<double> grad(params.size(), 0.0);
            for (std::size_t i = 0; i < params.size(); ++i) {
                auto plus = params;
                auto minus = params;
                plus[i] += kPi / 2.0;
                minus[i] -= kPi / 2.0;
                grad[i] = 0.5 * (energy_fn(plus) - energy_fn(minus));
            }
            for (std::size_t i = 0; i < params.size(); ++i) {
                params[i] -= step_size * grad[i];
            }
            const double e = eval(params);
            if (e < best) {
                best = e;
                hist.best_params = params;
            }
        }
        if (best < hist.energy) {
            hist.energy = best;
            hist.best_params = params;
        }
    }
    hist.energy = best;
    hist.best_params = params;
    hist.message = "ok";
    return hist;
}

void Session::vqe_configure(const std::string& json) {
    const auto j = nlohmann::json::parse(json.empty() ? "{}" : json);
    if (j.contains("layers")) vqe_.layers = std::max(1, j["layers"].get<int>());
    if (j.contains("optimizer")) vqe_.optimizer = j["optimizer"].get<std::string>();
    if (j.contains("stepSize")) vqe_.step_size = j["stepSize"].get<double>();
    if (j.contains("hamiltonian")) {
        if (j["hamiltonian"].is_string()) {
            vqe_.hamiltonian_name = j["hamiltonian"].get<std::string>();
        } else if (j["hamiltonian"].is_object() && j["hamiltonian"].contains("terms")) {
            vqe_.hamiltonian_name = "custom";
            vqe_.terms.clear();
            for (const auto& t : j["hamiltonian"]["terms"]) {
                vqe_.terms.push_back({t.at("pauli").get<std::string>(), t.at("coeff").get<double>()});
            }
        }
    }
    if (vqe_.hamiltonian_name == "h2") {
        vqe_.terms = h2_terms();
    } else if (vqe_.hamiltonian_name == "ising") {
        const int n = j.value("qubits", 2);
        vqe_.terms = ising_terms(n);
    } else if (vqe_.hamiltonian_name == "heisenberg") {
        const int n = j.value("qubits", 2);
        vqe_.terms = heisenberg_terms(n);
    } else if (vqe_.hamiltonian_name != "custom") {
        throw std::invalid_argument("unknown Hamiltonian: " + vqe_.hamiltonian_name);
    }
}

std::string Session::vqe_run(int max_iters) {
    if (vqe_.terms.empty()) vqe_.terms = h2_terms();
    const int n = static_cast<int>(vqe_.terms.front().pauli.size());
    const int layers = std::max(1, vqe_.layers);
    std::vector<double> params(static_cast<std::size_t>(layers * n), 0.3);
    auto energy_fn = [this, n](const std::vector<double>& p) {
        const auto ansatz = vqe_ansatz(p);
        qsim::Simulator sim(n);
        sim.load_circuit(ansatz);
        sim.run_all();
        return hamiltonian_energy(sim.state(), vqe_.terms);
    };
    vqe_result_ = optimize_params(params, max_iters, vqe_.optimizer, vqe_.step_size, energy_fn);
    vqe_result_.message = "VQE " + vqe_.hamiltonian_name;
    return vqe_result_json();
}

std::string Session::vqe_result_json() const {
    auto j = history_to_json(vqe_result_);
    j["hamiltonian"] = vqe_.hamiltonian_name;
    j["layers"] = vqe_.layers;
    j["optimizer"] = vqe_.optimizer;
    nlohmann::json terms = nlohmann::json::array();
    for (const auto& t : vqe_.terms) {
        terms.push_back({{"pauli", t.pauli}, {"coeff", t.coeff}});
    }
    j["terms"] = terms;
    return j.dump();
}

void Session::vqe_open_circuit() {
    const auto params =
        vqe_result_.best_params.empty()
            ? std::vector<double>(static_cast<std::size_t>(std::max(1, vqe_.layers) *
                                                          (vqe_.terms.empty() ? 2 : static_cast<int>(vqe_.terms.front().pauli.size()))),
                                  0.3)
            : vqe_result_.best_params;
    circuit_ = vqe_ansatz(params);
    description_ = "VQE ansatz (" + vqe_.hamiltonian_name + ")";
    assign_ids();
    simulator_ = qsim::Simulator(circuit_.num_qubits);
    simulator_.clear_history();
    sync_simulator();
}

void Session::qaoa_configure(const std::string& json) {
    const auto j = nlohmann::json::parse(json.empty() ? "{}" : json);
    if (j.contains("qubits")) qaoa_.qubits = std::clamp(j["qubits"].get<int>(), kMinQubits, kMaxQubits);
    if (j.contains("layers")) qaoa_.layers = std::max(1, j["layers"].get<int>());
    if (j.contains("optimizer")) qaoa_.optimizer = j["optimizer"].get<std::string>();
    if (j.contains("stepSize")) qaoa_.step_size = j["stepSize"].get<double>();
    if (j.contains("edges")) {
        qaoa_.edges.clear();
        for (const auto& e : j["edges"]) {
            qaoa_.edges.emplace_back(e.at(0).get<int>(), e.at(1).get<int>());
        }
    }
    if (qaoa_.edges.empty()) {
        qaoa_.edges = {{0, 1}, {1, 2}, {2, 3}, {3, 0}};
        qaoa_.qubits = 4;
    }
}

std::string Session::qaoa_run(int max_iters) {
    const int p_layers = std::max(1, qaoa_.layers);
    std::vector<double> params(static_cast<std::size_t>(2 * p_layers), 0.4);
    const auto terms = maxcut_terms(qaoa_.qubits, qaoa_.edges);
    auto energy_fn = [this, terms](const std::vector<double>& p) {
        const auto circ = qaoa_circuit(p);
        qsim::Simulator sim(qaoa_.qubits);
        sim.load_circuit(circ);
        sim.run_all();
        return hamiltonian_energy(sim.state(), terms);
    };
    qaoa_result_ = optimize_params(params, max_iters, qaoa_.optimizer, qaoa_.step_size, energy_fn);
    qaoa_result_.message = "QAOA MaxCut";
    return qaoa_result_json();
}

std::string Session::qaoa_result_json() const {
    auto j = history_to_json(qaoa_result_);
    j["qubits"] = qaoa_.qubits;
    j["layers"] = qaoa_.layers;
    j["optimizer"] = qaoa_.optimizer;
    nlohmann::json edges = nlohmann::json::array();
    for (const auto& [a, b] : qaoa_.edges) {
        edges.push_back({a, b});
    }
    j["edges"] = edges;
    return j.dump();
}

void Session::qaoa_open_circuit() {
    const auto params =
        qaoa_result_.best_params.empty()
            ? std::vector<double>(static_cast<std::size_t>(2 * std::max(1, qaoa_.layers)), 0.4)
            : qaoa_result_.best_params;
    circuit_ = qaoa_circuit(params);
    description_ = "QAOA MaxCut circuit";
    assign_ids();
    simulator_ = qsim::Simulator(circuit_.num_qubits);
    simulator_.clear_history();
    sync_simulator();
}

}  // namespace qforge
