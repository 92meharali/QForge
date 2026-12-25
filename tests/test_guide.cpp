#include "explain.hpp"

#include "qsim/json_io.hpp"
#include "qsim/simulator.hpp"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>

using namespace qsim;

namespace {
// The state after each gate, starting with the input.
std::vector<StateVector> walk(const Circuit& circuit) {
    Simulator sim(circuit.num_qubits);
    sim.load_circuit(circuit);
    std::vector<StateVector> states{sim.state()};
    while (!sim.at_end()) {
        sim.step_forward();
        states.push_back(sim.state());
    }
    return states;
}

CircuitDocument preset(const char* name) {
    return load_circuit_file(std::string(QFORGE_PRESETS) + "/" + name + ".json");
}
}  // namespace

TEST_CASE("Every example has a complete guide", "[guide]") {
    int count = 0;
    for (const auto& f : std::filesystem::directory_iterator(QFORGE_PRESETS)) {
        if (f.path().extension() != ".json") continue;
        CAPTURE(f.path().filename().string());
        const auto doc = load_circuit_file(f.path().string());
        const auto gates = doc.circuit.ordered_gates();
        CHECK_FALSE(doc.guide.intro.empty());
        CHECK_FALSE(doc.guide.result.empty());
        CHECK(doc.guide.steps.size() == gates.size());
        for (const auto& step : doc.guide.steps) CHECK_FALSE(step.empty());
        const auto states = walk(doc.circuit);
        for (std::size_t i = 0; i < gates.size(); ++i) {
            CHECK_FALSE(explain::title(gates[i]).empty());
            CHECK_FALSE(explain::role(gates[i]).empty());
            CHECK_FALSE(explain::changes(states[i], states[i + 1], gates[i]).empty());
        }
        ++count;
    }
    CHECK(count == 20);
}

TEST_CASE("Guide sentences match the simulated state", "[guide]") {
    using Lines = std::vector<std::string>;
    const auto bell = preset("bell_phi_plus").circuit;
    const auto gates = bell.ordered_gates();
    const auto states = walk(bell);
    CHECK(explain::title(gates[0]) == "Hadamard on q0");
    CHECK(explain::title(gates[1]) == "CNOT: q0 controls q1");
    CHECK(explain::changes(states[0], states[1], gates[0]) ==
          Lines{"Chance that q0 reads 1: 0% to 50%.", "Possible results: 00, 10."});
    CHECK(explain::changes(states[1], states[2], gates[1]) ==
          Lines{"Chance that q1 reads 1: 0% to 50%.", "q0 and q1 are now linked (entangled).",
                "Possible results: 00, 11."});

    // Undoing the CNOT unlinks the pair, and a CNOT with its control at 0 does nothing.
    CHECK(explain::changes(states[2], states[1], gates[1])[1] == "q0 and q1 are no longer linked.");
    CHECK(explain::changes(states[0], states[0], gates[1]) ==
          Lines{"Nothing this time. q0 is 0, so the gate does not act."});

    const auto kick = preset("phase_kick").circuit;
    const auto kicked = walk(kick);
    CHECK(explain::changes(kicked[2], kicked[3], kick.ordered_gates()[2]) ==
          Lines{"Every chance stays the same. Only the phase changed, which the colors show."});

    // The check in Grover's search links the qubits through the phase alone.
    const auto grover = preset("grover_2").circuit;
    const auto searched = walk(grover);
    CHECK(explain::changes(searched[2], searched[3], grover.ordered_gates()[2]).back() ==
          "q0 and q1 are now linked (entangled).");
}

TEST_CASE("Teleportation carries its input to the last qubit", "[guide]") {
    const auto states = walk(preset("teleportation").circuit);
    CHECK(std::abs(states[1].prob_qubit_zero(0) - .75) < 1e-9);
    CHECK(std::abs(states.back().prob_qubit_zero(2) - .75) < 1e-9);
    CHECK(std::abs(states.back().prob_qubit_zero(0) - .5) < 1e-9);
}

TEST_CASE("The guide explains conditions and blocks", "[guide]") {
    Circuit circuit;
    circuit.num_qubits = 2;
    circuit.blocks = {{"Mix"}};
    circuit.ops = {{GateKind::H, 0, 0, -1, -1, 0, 0, 0, 1}, {GateKind::T, 0, 0, -1, -1, 0, 0, 0, 2},
                   {GateKind::Measure, 1, 0, -1, -1, 0, 0, 0, 3}, {GateKind::X, 2, 1, -1, -1, 0, 0, 0, 4}};
    circuit.ops[0].block = circuit.ops[1].block = 0;
    circuit.ops[3].if_mask = circuit.ops[3].if_ones = 1;
    const auto steps = circuit.steps();
    const auto states = walk(circuit);
    REQUIRE(steps.size() == 3);
    CHECK(explain::title(circuit, steps[0]) == "Mix on q0");
    CHECK(explain::changes(states[0], states[1], circuit, steps[0])[0] == "Chance that q0 reads 1: 0% to 50%.");
    CHECK(explain::changes(states[1], states[2], circuit, steps[1])[1] == "Later gates depend on what q0 gives.");
    CHECK(explain::role(circuit, steps[2]).ends_with("It only runs when the measurements gave q0 = 1."));
    CHECK(explain::changes(states[2], states[3], circuit, steps[2])[0] == "Chance that q1 reads 1: 0% to 50%.");
}
