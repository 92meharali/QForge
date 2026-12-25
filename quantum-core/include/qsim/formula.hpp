#pragma once

#include "qsim/circuit.hpp"

#include <string>
#include <vector>

namespace qsim {
/// Works out an angle such as "2*(3.14 - k0)*sin(k1)", where k0 is the first value. Throws std::invalid_argument.
double evaluate(const std::string& formula, const std::vector<double>& values);
/// Sets every angle that follows a knob.
void apply_knobs(Circuit& circuit);
}  // namespace qsim
