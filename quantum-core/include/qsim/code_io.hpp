#pragma once

#include "qsim/circuit.hpp"

#include <string>

namespace qsim {

enum class Framework { Qiskit, PennyLane };

/// A complete Python program that builds the circuit.
std::string circuit_to_code(const Circuit& circuit, Framework framework);

/// Moves every gate as far left as its wires allow, keeping the order. Neighboring barriers stay in line.
/// Closed blocks share one column. One with other gates in between can't close, so it comes back open.
Circuit packed(Circuit circuit);

/// The same text for circuits that differ only in open blocks and knob positions.
std::string circuit_key(Circuit circuit);

}  // namespace qsim
