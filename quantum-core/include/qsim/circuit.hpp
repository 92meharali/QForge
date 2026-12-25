#pragma once

#include "qsim/types.hpp"

#include <array>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace qsim {

struct CircuitOp {
    GateKind kind = GateKind::I;
    int column = 0;
    int qubit = 0;       // primary / control1
    int qubit2 = -1;     // target / control2
    int qubit3 = -1;     // toffoli target
    double param1 = 0.0;
    double param2 = 0.0;
    double param3 = 0.0;
    int id = 0;          // unique id for UI selection
    // Runs only when each measured qubit in the mask gave its bit in if_ones. Bit q stands for qubit q.
    int if_mask = 0;
    int if_ones = 0;
    int block = -1;      // innermost block, an index into Circuit::blocks
    std::array<std::string, 3> formula{};  // angles that follow the knobs, see formula.hpp
};

/// Several gates under one name. While closed it is drawn and played as a single gate in one column.
struct Block {
    std::string name;
    int parent = -1;
    bool open = false;
};

/// An open parameter of the code the circuit came from.
struct Knob {
    std::string name;
    double value = 0.0;
};

/// What one press of Step plays: a gate, or all gates of a closed block.
struct Step {
    std::vector<CircuitOp> ops;
    int block = -1;
    int column = 0;
};

struct Circuit {
    int num_qubits = 2;
    std::vector<CircuitOp> ops;
    std::vector<Block> blocks;
    std::vector<Knob> knobs;

    int num_columns() const;
    /// Non-barrier operations placed on the circuit
    int gate_count() const;
    /// Deepest time column index + 1 (non-barrier gates only)
    int depth() const;
    void add_op(CircuitOp op);
    bool remove_op(int id);
    std::optional<CircuitOp> op_at(int qubit, int column) const;
    void clear();

    /// Chronological gate list (barriers excluded), sorted by column then qubit
    std::vector<CircuitOp> ordered_gates() const;
    std::vector<Step> steps() const;

    /// The outermost closed block around this gate, or -1 when the gate itself is visible
    int closed_block(const CircuitOp& op) const;
    bool inside(const CircuitOp& op, int block) const;
    /// First and last wire of a block, conditions included
    std::pair<int, int> block_span(int block) const;
};

/// Every wire a gate touches, conditions left out
std::vector<int> gate_wires(const CircuitOp& op);
/// First and last wire of a gate, conditions included
std::pair<int, int> gate_span(const CircuitOp& op);
/// Why a condition can't work, such as a qubit that is never measured. Empty when all are fine.
std::string condition_problem(const Circuit& circuit);
/// Qubits whose measured value a new gate in this column could depend on, as a mask
int measured_before(const Circuit& circuit, const CircuitOp& op);
/// A measured qubit is changed later, so the chances have to follow every possible answer.
bool reuses_measured_qubit(const Circuit& circuit);

}  // namespace qsim
