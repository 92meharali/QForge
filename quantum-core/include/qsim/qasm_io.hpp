#pragma once

#include "qsim/circuit.hpp"

#include <string>

namespace qsim {

/// OpenQASM 2.0 subset with one qreg q and optional matching creg c.
std::string circuit_to_qasm(const Circuit& circuit);

Circuit circuit_from_qasm(const std::string& qasm);

Circuit load_qasm_file(const std::string& path);
void save_qasm_file(const std::string& path, const Circuit& circuit);

/// Invalid gate operands omitted during export.
int count_unsupported_qasm_gates(const Circuit& circuit);

}  // namespace qsim
