#include "explain.hpp"

#include "qsim/analysis.hpp"
#include "qsim/gates.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numbers>

using qsim::CircuitOp;
using Gate = qsim::GateKind;

namespace {
std::string wire(int q) { return "q" + std::to_string(q); }

std::string percent(double p) {
    char out[16];
    const double v = std::max(0., 100 * p);  // rounding can leave -0
    std::snprintf(out, sizeof(out), v > .05 && v < .95 ? "%.1f%%" : "%.0f%%", v);
    return out;
}

std::string degrees(double radians) {
    return std::to_string(std::lround(radians * 180 / std::numbers::pi)) + " degrees";
}

std::string list(const std::vector<int>& qs) {
    std::string s = wire(qs[0]);
    for (std::size_t i = 1; i < qs.size(); ++i) s += (i + 1 == qs.size() ? " and " : ", ") + wire(qs[i]);
    return s;
}

// `touched` are the wires the step acts on or depends on, `controls` the ones that must be 1 for it to act.
std::vector<std::string> compare(const qsim::StateVector& before, const qsim::StateVector& after,
                                 const std::vector<int>& touched, const std::vector<int>& controls);

// "00" instead of the ket "|00>".
std::string digits(int index, int qubits) {
    auto label = qsim::basis_label(index, qubits);
    std::erase_if(label, [](char c) { return c != '0' && c != '1'; });
    return label;
}
std::vector<int> block_wires(const qsim::Step& step) {
    int mask = 0;
    for (const auto& op : step.ops) {
        mask |= op.if_mask;
        for (int q : qsim::gate_wires(op)) mask |= 1 << q;
    }
    std::vector<int> out;
    for (int q = 0; mask >> q; ++q)
        if (mask >> q & 1) out.push_back(q);
    return out;
}

bool shared_condition(const qsim::Step& step) {
    return std::all_of(step.ops.begin(), step.ops.end(), [&](const auto& op) {
        return op.if_mask == step.ops[0].if_mask && op.if_ones == step.ops[0].if_ones;
    });
}
}  // namespace

namespace explain {
std::string title(const CircuitOp& op) {
    const std::string name = qsim::gate_info(op.kind).name;
    switch (op.kind) {
        case Gate::SWAP:
            return "Swap " + wire(op.qubit) + " and " + wire(op.qubit2);
        case Gate::CZ:
            return name + " on " + wire(op.qubit) + " and " + wire(op.qubit2);
        case Gate::CCX:
            return name + ": " + wire(op.qubit) + " and " + wire(op.qubit2) + " control " + wire(op.qubit3);
        case Gate::CNOT:
        case Gate::CRx:
        case Gate::CRy:
        case Gate::CRz:
            return name + ": " + wire(op.qubit) + " controls " + wire(op.qubit2);
        default:
            return name + " on " + wire(op.qubit);
    }
}

std::string role(const CircuitOp& op) {
    auto turn = [&](const char* axis, int q) {
        return "Rotates " + wire(q) + " around the " + axis + " axis by " + degrees(op.param1);
    };
    const std::string when = ", but only where " + wire(op.qubit) + " is 1.";
    switch (op.kind) {
        case Gate::Rx:
            return turn("X", op.qubit) + ".";
        case Gate::Ry:
            return turn("Y", op.qubit) + ".";
        case Gate::Rz:
            return turn("Z", op.qubit) + ".";
        case Gate::CRx:
            return turn("X", op.qubit2) + when;
        case Gate::CRy:
            return turn("Y", op.qubit2) + when;
        case Gate::CRz:
            return turn("Z", op.qubit2) + when;
        case Gate::CNOT:
            return "Flips " + wire(op.qubit2) + when;
        case Gate::CCX:
            return "Flips " + wire(op.qubit3) + ", but only where " + wire(op.qubit) + " and " + wire(op.qubit2) +
                   " are both 1.";
        default:
            return qsim::gate_info(op.kind).tooltip;
    }
}

std::vector<std::string> changes(const qsim::StateVector& before, const qsim::StateVector& after,
                                 const CircuitOp& op) {
    if (op.kind == Gate::Measure) return {"The state stays as it is until you measure at the end."};
    auto touched = qsim::gate_wires(op);
    std::vector<int> controls;
    if (op.kind != Gate::SWAP) controls.assign(touched.begin(), touched.end() - 1);
    for (int q = 0; op.if_mask >> q; ++q)
        if (op.if_mask >> q & 1) {
            touched.push_back(q);
            if (op.if_ones >> q & 1) controls.push_back(q);
        }
    return compare(before, after, touched, controls);
}

std::string condition(const CircuitOp& op) {
    std::string out;
    for (int q = 0; op.if_mask >> q; ++q)
        if (op.if_mask >> q & 1)
            out += (out.empty() ? "" : " and ") + wire(q) + " = " + (op.if_ones >> q & 1 ? "1" : "0");
    return out;
}

std::string title(const qsim::Circuit& circuit, const qsim::Step& step) {
    if (step.block < 0) return title(step.ops[0]);
    return circuit.blocks[step.block].name + " on " + list(block_wires(step));
}

std::string role(const qsim::Circuit&, const qsim::Step& step) {
    const auto when = condition(step.ops[0]);
    const std::string only = when.empty() ? "" : " It only runs when the measurements gave " + when + ".";
    if (step.block < 0) return role(step.ops[0]) + only;
    return "A block of " + std::to_string(step.ops.size()) + " gates. Click it outside the guide to see what is inside." +
           (shared_condition(step) ? only : "");
}

std::vector<std::string> changes(const qsim::StateVector& before, const qsim::StateVector& after,
                                 const qsim::Circuit& circuit, const qsim::Step& step) {
    const auto& op = step.ops[0];
    if (step.block < 0 && op.kind == Gate::Measure &&
        std::any_of(circuit.ops.begin(), circuit.ops.end(), [&](const auto& other) { return other.if_mask >> op.qubit & 1; }))
        return {"The table stays the same, because it covers every possible answer.",
                "Later gates depend on what " + wire(op.qubit) + " gives."};
    if (step.block < 0) return changes(before, after, op);
    return compare(before, after, block_wires(step), {});
}
}  // namespace explain

namespace {
std::vector<std::string> compare(const qsim::StateVector& before, const qsim::StateVector& after,
                                 const std::vector<int>& touched, const std::vector<int>& controls) {
    if (qsim::fidelity(before, after) > 1 - 1e-9) {
        for (int q : controls)
            if (before.prob_qubit_zero(q) > 1 - 1e-9)
                return {"Nothing this time. " + wire(q) + " is 0, so the gate does not act."};
        return {"Nothing you could notice. The state is the same as before."};
    }

    const int size = static_cast<int>(after.size()), qubits = after.num_qubits();
    std::vector<int> was, now;
    bool chances_moved = false;
    for (int i = 0; i < size; ++i) {
        const double p = before.probability(i), q = after.probability(i);
        if (p > 1e-9) was.push_back(i);
        if (q > 1e-9) now.push_back(i);
        chances_moved |= std::abs(p - q) > 1e-9;
    }
    std::vector<std::string> out;
    if (!chances_moved) out.push_back("Every chance stays the same. Only the phase changed, which the colors show.");
    for (int q : touched) {
        const double p = 1 - before.prob_qubit_zero(q), r = 1 - after.prob_qubit_zero(q);
        if (std::abs(p - r) > 5e-4)
            out.push_back("Chance that " + wire(q) + " reads 1: " + percent(p) + " to " + percent(r) + ".");
    }
    if (touched.size() > 1) {
        auto linked = [](const qsim::StateVector& state, int q) {
            return qsim::entanglement_entropy(qsim::compute_qubit_view(state, q)) > .001;
        };
        std::vector<int> joined, left;
        for (int q : touched) {
            const bool a = linked(before, q), b = linked(after, q);
            if (!a && b) joined.push_back(q);
            if (a && !b) left.push_back(q);
        }
        if (joined.size() > 1)
            out.push_back(list(joined) + " are now linked (entangled).");
        else if (joined.size() == 1)
            out.push_back(wire(joined[0]) + " is now linked (entangled) with the others.");
        if (!left.empty()) out.push_back(list(left) + (left.size() > 1 ? " are" : " is") + " no longer linked.");
    }
    if (was != now) {
        if (now.size() == 1)
            out.push_back("Only " + digits(now[0], qubits) + " is possible now.");
        else if (now.size() <= 4) {
            std::string s = "Possible results: ";
            for (std::size_t i = 0; i < now.size(); ++i) s += (i ? ", " : "") + digits(now[i], qubits);
            out.push_back(s + ".");
        } else
            out.push_back(std::to_string(now.size()) + " results are possible now.");
    }
    if (out.empty()) out.push_back("The chances of the combined results shift. See the table.");
    return out;
}
}  // namespace
