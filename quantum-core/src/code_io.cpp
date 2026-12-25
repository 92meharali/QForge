#include "qsim/code_io.hpp"

#include "qsim/gates.hpp"
#include "qsim/json_io.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <numbers>
#include <tuple>
#include <utility>
#include <vector>

namespace qsim {
namespace {
// Fractions of pi where they are exact, otherwise the shortest text that reads back as the same number.
std::string angle(double value) {
    if (value == 0) return "0";
    const double turns = value / std::numbers::pi;
    for (int d : {1, 2, 3, 4, 6, 8, 12, 16}) {
        const double n = std::round(turns * d);
        if (n == 0 || std::abs(n) > 64 || std::abs(turns * d - n) > 1e-12) continue;
        const int k = static_cast<int>(std::abs(n));
        std::string out = n < 0 ? "-" : "";
        if (k != 1) out += std::to_string(k) + " * ";
        out += "pi";
        return d == 1 ? out : out + " / " + std::to_string(d);
    }
    char text[40];
    for (int digits = 6; digits <= 17; ++digits) {
        std::snprintf(text, sizeof(text), "%.*g", digits, value);
        if (std::strtod(text, nullptr) == value) break;
    }
    return text;
}

std::string angles(const CircuitOp& op) {
    if (op.kind != GateKind::U) return angle(op.param1);
    return angle(op.param1) + ", " + angle(op.param2) + ", " + angle(op.param3);
}

std::string list(const std::vector<int>& items) {
    std::string out;
    for (int item : items) out += (out.empty() ? "" : ", ") + std::to_string(item);
    return out;
}

const char* qiskit_name(GateKind kind) {
    switch (kind) {
        case GateKind::I: return "id";
        case GateKind::H: return "h";
        case GateKind::X: return "x";
        case GateKind::Y: return "y";
        case GateKind::Z: return "z";
        case GateKind::S: return "s";
        case GateKind::T: return "t";
        case GateKind::Sdg: return "sdg";
        case GateKind::Tdg: return "tdg";
        case GateKind::Rx: return "rx";
        case GateKind::Ry: return "ry";
        case GateKind::Rz: return "rz";
        case GateKind::U: return "u";
        case GateKind::CNOT: return "cx";
        case GateKind::CZ: return "cz";
        case GateKind::SWAP: return "swap";
        case GateKind::CCX: return "ccx";
        case GateKind::CRx: return "crx";
        case GateKind::CRy: return "cry";
        case GateKind::CRz: return "crz";
        case GateKind::Barrier: return "barrier";
        case GateKind::Measure: return "measure";
    }
    return "id";
}

const char* pennylane_name(GateKind kind) {
    switch (kind) {
        case GateKind::I: return "Identity";
        case GateKind::H: return "Hadamard";
        case GateKind::X: return "PauliX";
        case GateKind::Y: return "PauliY";
        case GateKind::Z: return "PauliZ";
        case GateKind::S: return "S";
        case GateKind::T: return "T";
        case GateKind::Sdg: return "S";
        case GateKind::Tdg: return "T";
        case GateKind::Rx: return "RX";
        case GateKind::Ry: return "RY";
        case GateKind::Rz: return "RZ";
        case GateKind::U: return "U3";
        case GateKind::CNOT: return "CNOT";
        case GateKind::CZ: return "CZ";
        case GateKind::SWAP: return "SWAP";
        case GateKind::CCX: return "Toffoli";
        case GateKind::CRx: return "CRX";
        case GateKind::CRy: return "CRY";
        case GateKind::CRz: return "CRZ";
        case GateKind::Barrier: return "Barrier";
        case GateKind::Measure: return "measure";
    }
    return "Identity";
}

std::string qiskit_line(const CircuitOp& op, const std::vector<int>& on) {
    std::string start;
    int deep = 0;
    for (int q = 0; op.if_mask >> q; ++q)
        if (op.if_mask >> q & 1) {
            start += "with qc.if_test((" + std::to_string(q) + ", " + std::to_string(op.if_ones >> q & 1) + ")):\n";
            start += std::string(static_cast<std::size_t>(4 * ++deep), ' ');
        }
    std::string line = start + "qc." + qiskit_name(op.kind) + "(";
    if (gate_info(op.kind).is_parametric) line += angles(op) + ", ";
    line += list(on);
    if (op.kind == GateKind::Measure) line += ", " + std::to_string(op.qubit);
    return line + ")";
}

std::string pennylane_line(const CircuitOp& op, const std::vector<int>& on, bool named) {
    const std::string target = on.size() == 1 && op.kind != GateKind::Barrier ? list(on) : "[" + list(on) + "]";
    if (op.kind == GateKind::Measure) return (named ? "m" + target + " = " : "") + "qml.measure(" + target + ")";
    const std::string angle = gate_info(op.kind).is_parametric ? angles(op) + ", " : "";
    std::string gate = std::string("qml.") + pennylane_name(op.kind);
    const bool adjoint = op.kind == GateKind::Sdg || op.kind == GateKind::Tdg;
    if (!op.if_mask) {
        gate += "(" + angle + "wires=" + target + ")";
        return adjoint ? "qml.adjoint(" + gate + ")" : gate;
    }
    std::string condition;
    const bool several = (op.if_mask & (op.if_mask - 1)) != 0;
    for (int q = 0; op.if_mask >> q; ++q) {
        if (!(op.if_mask >> q & 1)) continue;
        const std::string name = "m" + std::to_string(q);
        const bool one = op.if_ones >> q & 1;
        condition += (condition.empty() ? "" : " & ") + (one ? name : several ? "(" + name + " == 0)" : name + " == 0");
    }
    return "qml.cond(" + condition + ", " + (adjoint ? "qml.adjoint(" + gate + ")" : gate) + ")(" + angle + "wires=" + target + ")";
}

std::vector<CircuitOp> in_order(const Circuit& circuit) {
    auto ops = circuit.ops;
    std::stable_sort(ops.begin(), ops.end(), [](const auto& a, const auto& b) {
        return a.column == b.column ? a.id < b.id : a.column < b.column;
    });
    return ops;
}
}  // namespace

std::string circuit_to_code(const Circuit& circuit, Framework framework) {
    const bool qiskit = framework == Framework::Qiskit;
    const auto ops = in_order(circuit);
    const std::string count = std::to_string(circuit.num_qubits);
    const bool named = std::any_of(ops.begin(), ops.end(), [](const auto& op) { return op.if_mask != 0; });
    std::string body;
    for (std::size_t i = 0; i < ops.size(); ++i) {
        auto on = gate_wires(ops[i]);
        if (ops[i].kind == GateKind::Barrier)
            while (i + 1 < ops.size() && ops[i + 1].kind == GateKind::Barrier && ops[i + 1].column == ops[i].column)
                on.push_back(ops[++i].qubit);
        body += qiskit ? qiskit_line(ops[i], on) : "    " + pennylane_line(ops[i], on, named);
        body += '\n';
    }
    std::string out = body.find("pi") != std::string::npos ? "from math import pi\n" : "";
    if (qiskit) {
        const bool measured = std::any_of(ops.begin(), ops.end(), [](const auto& op) { return op.kind == GateKind::Measure; });
        return out + "from qiskit import QuantumCircuit\n\nqc = QuantumCircuit(" + count + (measured ? ", " + count : "") +
               ")\n" + body;
    }
    return out + "import pennylane as qml\n\ndev = qml.device(\"default.qubit\", wires=" + count +
           ")\n\n@qml.qnode(dev)\ndef circuit():\n" + body + "    return qml.probs(wires=range(" + count + "))\n";
}

Circuit packed(Circuit circuit) {
    auto& ops = circuit.ops;
    // A gate placed between those of a closed block, on its wires, keeps the block from closing.
    for (bool again = !circuit.blocks.empty(); again;) {
        again = false;
        ops = in_order(circuit);
        for (int b = 0; b < static_cast<int>(circuit.blocks.size()) && !again; ++b) {
            if (circuit.blocks[b].open) continue;
            auto mine = [&](const CircuitOp& op) { return circuit.closed_block(op) == b; };
            const auto first = std::find_if(ops.begin(), ops.end(), mine);
            if (first == ops.end()) continue;
            const auto last = std::find_if(ops.rbegin(), ops.rend(), mine).base();
            const auto [low, high] = circuit.block_span(b);
            for (auto it = first; it != last && !again; ++it) {
                const auto [from, to] = gate_span(*it);
                again = !mine(*it) && from <= high && to >= low;
            }
            if (again) circuit.blocks[b].open = true;
            else std::stable_partition(first, last, mine);
        }
    }
    if (circuit.blocks.empty()) ops = in_order(circuit);
    std::vector<int> free(static_cast<std::size_t>(circuit.num_qubits), 0);
    // Other gates stay out of an open block's frame, or it couldn't close again.
    std::vector<int> left(circuit.blocks.size(), 0);
    std::vector<bool> entered(circuit.blocks.size(), false);
    for (const auto& op : ops)
        for (int b = op.block; b >= 0; b = circuit.blocks[b].parent) ++left[b];
    auto line_up = [&](int block) {
        const auto [low, high] = circuit.block_span(block);
        std::fill(free.begin() + low, free.begin() + high + 1, *std::max_element(free.begin() + low, free.begin() + high + 1));
    };
    for (std::size_t i = 0; i < ops.size();) {
        // Everything between the first and the last wire, so connecting lines never cross another gate.
        auto [first, last] = gate_span(ops[i]);
        std::size_t end = i + 1;
        if (const int block = circuit.closed_block(ops[i]); block >= 0) {
            std::tie(first, last) = circuit.block_span(block);
            while (end < ops.size() && circuit.closed_block(ops[end]) == block) ++end;
        } else if (ops[i].kind == GateKind::Barrier) {
            std::vector<int> seen{ops[i].qubit};
            while (end < ops.size() && ops[end].kind == GateKind::Barrier &&
                   std::find(seen.begin(), seen.end(), ops[end].qubit) == seen.end())
                seen.push_back(ops[end++].qubit);
            first = *std::min_element(seen.begin(), seen.end());
            last = *std::max_element(seen.begin(), seen.end());
        }
        for (int b = ops[i].block; b >= 0; b = circuit.blocks[b].parent)
            if (!entered[b]) {
                entered[b] = true;
                line_up(b);
            }
        const int column = *std::max_element(free.begin() + first, free.begin() + last + 1);
        const std::size_t start = i;
        for (; i < end; ++i) ops[i].column = column;
        std::fill(free.begin() + first, free.begin() + last + 1, column + 1);
        for (std::size_t k = start; k < end; ++k)
            for (int b = ops[k].block; b >= 0; b = circuit.blocks[b].parent)
                if (--left[b] == 0) line_up(b);
    }
    return circuit;
}

std::string circuit_key(Circuit circuit) {
    for (auto& block : circuit.blocks) block.open = false;
    if (!circuit.blocks.empty()) circuit = packed(std::move(circuit));
    circuit.ops = in_order(circuit);
    for (auto& knob : circuit.knobs) knob.value = 0;
    for (auto& op : circuit.ops) {
        double* angles[] = {&op.param1, &op.param2, &op.param3};
        for (int i = 0; i < 3; ++i)
            if (!op.formula[i].empty()) *angles[i] = 0;
    }
    return circuit_to_json(circuit);
}
}  // namespace qsim
