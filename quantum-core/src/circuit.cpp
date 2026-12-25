#include "qsim/gates.hpp"
#include "qsim/circuit.hpp"

#include <algorithm>

namespace qsim {

int Circuit::num_columns() const {
    if (ops.empty()) return 0;
    int max_col = 0;
    for (const auto& op : ops) {
        max_col = std::max(max_col, op.column);
    }
    return max_col + 1;
}

int Circuit::gate_count() const {
    int count = 0;
    for (const auto& op : ops) {
        if (op.kind != GateKind::Barrier) ++count;
    }
    return count;
}

int Circuit::depth() const {
    int max_col = -1;
    for (const auto& op : ops) {
        if (op.kind != GateKind::Barrier) {
            max_col = std::max(max_col, op.column);
        }
    }
    return max_col + 1;
}

void Circuit::add_op(CircuitOp op) {
    ops.push_back(std::move(op));
}

bool Circuit::remove_op(int id) {
    const auto it = std::remove_if(ops.begin(), ops.end(),
                                   [id](const CircuitOp& op) { return op.id == id; });
    if (it == ops.end()) return false;
    ops.erase(it, ops.end());
    return true;
}

std::optional<CircuitOp> Circuit::op_at(int qubit, int column) const {
    std::vector<int> checked;
    for (const auto& op : ops) {
        if (op.column != column) continue;
        if (op.if_mask >> qubit & 1) return op;
        for (int q : gate_wires(op))
            if (q == qubit) return op;
        // A closed block covers the wires between its own too.
        const int block = blocks.empty() ? -1 : closed_block(op);
        if (block < 0 || std::find(checked.begin(), checked.end(), block) != checked.end()) continue;
        checked.push_back(block);
        const auto [low, high] = block_span(block);
        if (low <= qubit && qubit <= high) return op;
    }
    return std::nullopt;
}

void Circuit::clear() {
    ops.clear();
    blocks.clear();
    knobs.clear();
}

std::vector<CircuitOp> Circuit::ordered_gates() const {
    std::vector<CircuitOp> gates;
    gates.reserve(ops.size());
    for (const auto& op : ops) {
        if (op.kind != GateKind::Barrier) {
            gates.push_back(op);
        }
    }
    std::sort(gates.begin(), gates.end(), [](const CircuitOp& a, const CircuitOp& b) {
        if (a.column != b.column) return a.column < b.column;
        return a.id < b.id;
    });
    return gates;
}

std::vector<Step> Circuit::steps() const {
    std::vector<Step> out;
    std::vector<int> place(blocks.size(), -1);
    for (auto& op : ordered_gates()) {
        const int block = closed_block(op);
        if (block >= 0 && place[block] >= 0) {
            out[place[block]].ops.push_back(std::move(op));
            continue;
        }
        if (block >= 0) place[block] = static_cast<int>(out.size());
        const int column = op.column;
        out.push_back({{std::move(op)}, block, column});
    }
    return out;
}

int Circuit::closed_block(const CircuitOp& op) const {
    int found = -1;
    for (int b = op.block; b >= 0; b = blocks[b].parent)
        if (!blocks[b].open) found = b;
    return found;
}

bool Circuit::inside(const CircuitOp& op, int block) const {
    for (int b = op.block; b >= 0; b = blocks[b].parent)
        if (b == block) return true;
    return false;
}

std::pair<int, int> Circuit::block_span(int block) const {
    int low = num_qubits, high = -1;
    for (const auto& op : ops) {
        if (!inside(op, block)) continue;
        const auto [a, b] = gate_span(op);
        low = std::min(low, a);
        high = std::max(high, b);
    }
    return {low, high};
}

std::vector<int> gate_wires(const CircuitOp& op) {
    const int count = gate_info(op.kind).num_qubits;
    std::vector<int> out{op.qubit};
    if (count > 1) out.push_back(op.qubit2);
    if (count > 2) out.push_back(op.qubit3);
    return out;
}

std::pair<int, int> gate_span(const CircuitOp& op) {
    const auto wires = gate_wires(op);
    auto [low, high] = std::minmax_element(wires.begin(), wires.end());
    int a = *low, b = *high;
    for (int q = 0; op.if_mask >> q; ++q)
        if (op.if_mask >> q & 1) {
            a = std::min(a, q);
            b = std::max(b, q);
        }
    return {a, b};
}

namespace {
// Whether the measured value of q still describes it after this gate.
bool keeps_value(const CircuitOp& op, int q) {
    switch (op.kind) {
        case GateKind::I:
        case GateKind::Z:
        case GateKind::S:
        case GateKind::T:
        case GateKind::Sdg:
        case GateKind::Tdg:
        case GateKind::Rz:
        case GateKind::CZ:
        case GateKind::CRz:
        case GateKind::Barrier:
        case GateKind::Measure:
            return true;
        case GateKind::U:
            return op.param1 == 0.0 && op.formula[0].empty();
        case GateKind::CNOT:
        case GateKind::CRx:
        case GateKind::CRy:
            return q != op.qubit2;
        case GateKind::CCX:
            return q != op.qubit3;
        default:
            return false;
    }
}
}  // namespace

std::string condition_problem(const Circuit& circuit) {
    if (std::none_of(circuit.ops.begin(), circuit.ops.end(), [](const auto& op) { return op.if_mask != 0; })) return {};
    int measured = 0;
    for (const auto& op : circuit.ordered_gates()) {
        if (op.if_mask && op.kind == GateKind::Measure) return "A measurement can't depend on another one.";
        for (int q = 0; op.if_mask >> q; ++q) {
            if (!(op.if_mask >> q & 1)) continue;
            if (!(measured >> q & 1))
                return "A gate depends on q" + std::to_string(q) + ", so measure q" + std::to_string(q) + " before it.";
        }
        if (op.kind == GateKind::Measure)
            for (int q : gate_wires(op)) measured |= 1 << q;
    }
    return {};
}

int measured_before(const Circuit& circuit, const CircuitOp& target) {
    int measured = 0;
    for (const auto& op : circuit.ordered_gates()) {
        if (op.column >= target.column) break;
        for (int q : gate_wires(op)) {
            if (op.kind == GateKind::Measure) measured |= 1 << q;
            else if (!keeps_value(op, q)) measured &= ~(1 << q);
        }
    }
    for (int q : gate_wires(target)) measured &= ~(1 << q);
    return measured;
}

bool reuses_measured_qubit(const Circuit& circuit) {
    int measured = 0;
    for (const auto& op : circuit.ordered_gates()) {
        for (int q : gate_wires(op)) {
            if ((measured >> q & 1) && !keeps_value(op, q)) return true;
            if (op.kind == GateKind::Measure) measured |= 1 << q;
        }
    }
    return false;
}

}  // namespace qsim
