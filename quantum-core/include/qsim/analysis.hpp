#pragma once

#include "qsim/simulator.hpp"

namespace qsim {

// Entanglement in bits between one qubit and the rest of a pure register.
double entanglement_entropy(const QubitView& qubit);
double fidelity(const StateVector& a, const StateVector& b);

struct SweepPoint {
    double angle;
    double probability_one;
};

// Evaluate the full circuit, varying only param1 of the specified operation.
// Measurement markers are non-collapsing. The endpoints are -2pi and +2pi.
std::vector<SweepPoint> sweep_rotation(const Circuit& circuit, InitialStatePreset initial,
                                       int gate_id, int readout_qubit);

std::string state_csv(const StateVector& state, const std::vector<std::pair<int, int>>& histogram);
std::string sweep_csv(const std::vector<SweepPoint>& points, int readout_qubit);

} // namespace qsim
