#pragma once

#include "theme.hpp"

#include "qsim/circuit.hpp"
#include "qsim/gates.hpp"

#include <functional>

// Gate drawing shared by the circuit grid and the small previews of the examples.
namespace art {
// Where the wires run. A scale of 1 is a 34 by 30 gate.
struct Wires {
    float first, spacing, scale = 1;
    bool still = false;  // skip the pop-in animation
    float y(int qubit) const { return first + static_cast<float>(qubit) * spacing; }
};

const char* label(qsim::GateKind kind);
void gate(ImDrawList* dl, const qsim::CircuitOp& op, float x, const Wires& wires, ImU32 on = theme::ink);
// Everything on the wires. A closed block is one box, an open one gets a frame with its name.
// `column` gives the middle of a column and `room` its width.
void gates(ImDrawList* dl, const qsim::Circuit& circuit, const std::function<float(int)>& column, float room, const Wires& wires,
           const std::function<ImU32(const qsim::CircuitOp&)>& shade = {});
void circuit(ImDrawList* dl, const qsim::Circuit& circuit, ImVec2 at, ImVec2 size);
}  // namespace art
