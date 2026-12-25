#pragma once

#include "qsim/circuit.hpp"
#include "qsim/state_vector.hpp"

#include <string>
#include <vector>

// Plain sentences about gates and what they did to a state. No ImGui, so the tests can check them.
namespace explain {
std::string title(const qsim::CircuitOp& op);  // "CNOT: q0 controls q1"
std::string role(const qsim::CircuitOp& op);   // what this gate does in general
std::vector<std::string> changes(const qsim::StateVector& before, const qsim::StateVector& after,
                                 const qsim::CircuitOp& op);

// The same for one step of a circuit, which may be a closed block or depend on a measurement.
std::string title(const qsim::Circuit& circuit, const qsim::Step& step);
std::string role(const qsim::Circuit& circuit, const qsim::Step& step);
std::vector<std::string> changes(const qsim::StateVector& before, const qsim::StateVector& after,
                                 const qsim::Circuit& circuit, const qsim::Step& step);
std::string condition(const qsim::CircuitOp& op);  // "q0 = 1 and q1 = 0", empty without one
}  // namespace explain
