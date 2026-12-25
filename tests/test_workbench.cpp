#include <catch2/catch_test_macros.hpp>

#include "qsim/analysis.hpp"
#include "qsim/gates.hpp"
#include "qsim/json_io.hpp"
#include "qsim/qasm_io.hpp"

#include <filesystem>
#include <numbers>

using namespace qsim;

namespace {
constexpr double tol = 1e-10;

Circuit preset(const std::string& name) {
    return load_circuit_file(std::string(QFORGE_PRESETS) + "/" + name + ".json").circuit;
}

StateVector run(const Circuit& circuit, int input = 0) {
    StateVector state(circuit.num_qubits);
    state.collapse(input);
    for (const auto& op : circuit.ordered_gates())
        apply_gate(state, op.kind, op.qubit, op.qubit2, op.qubit3, op.param1, op.param2, op.param3);
    return state;
}
}  // namespace

TEST_CASE("Bloch Y follows the Pauli Y convention", "[analysis]") {
    StateVector state(1);
    apply_1q_gate(state, 0, GateKind::H);
    apply_1q_gate(state, 0, GateKind::S);
    const auto q = compute_qubit_view(state, 0);
    CHECK(std::abs(q.bloch_y - 1) < tol);
    CHECK(entanglement_entropy(q) == 0);
    apply_1q_gate(state, 0, GateKind::Z);
    CHECK(std::abs(compute_qubit_view(state, 0).bloch_y + 1) < tol);
}

TEST_CASE("Fidelity separates relative and global phase", "[analysis]") {
    const auto bell = run(preset("bell_phi_plus"));
    CHECK(std::abs(entanglement_entropy(compute_qubit_view(bell, 1)) - 1) < tol);
    auto varied = bell;
    for (auto& amp : varied.amplitudes()) amp *= Complex(0, 1);
    CHECK(std::abs(fidelity(varied, bell) - 1) < tol);
    apply_1q_gate(varied, 0, GateKind::Z);
    CHECK(fidelity(varied, bell) < tol);
    CHECK_THROWS(fidelity(bell, StateVector(3)));
}

TEST_CASE("Fringe sweep matches the analytic probability on both wires", "[analysis]") {
    const auto c = preset("interference");
    for (int q : {0, 1}) {
        const auto points = sweep_rotation(c, InitialStatePreset::AllZero, c.ops[1].id, q);
        REQUIRE(points.size() == 65);
        for (const auto& p : points)
            CHECK(std::abs(p.probability_one - std::pow(std::sin(p.angle / 2), 2)) < tol);
        CHECK(sweep_csv(points, q).find("probability_q" + std::to_string(q)) != std::string::npos);
    }
    CHECK_THROWS(sweep_rotation(c, InitialStatePreset::AllZero, c.ops[0].id, 0));
    CHECK_THROWS(sweep_rotation(c, InitialStatePreset::AllZero, c.ops[1].id, 2));
    CHECK(std::abs(sweep_rotation(c, InitialStatePreset::AllOne, c.ops[1].id, 0)[32].probability_one - 1) <
          tol);
}

TEST_CASE("Seeded shot batches are reproducible and independent of state evolution", "[analysis]") {
    Simulator sim(2);
    sim.load_circuit(preset("bell_phi_plus"));
    sim.run_all();
    const auto a = sim.sample_shots(100000, 123);
    REQUIRE(a.size() == 2);
    CHECK(a[0].second + a[1].second == 100000);
    CHECK(a[0].second < 51000);
    CHECK(sim.sample_shots(100000, 123) == a);
    CHECK(sim.sample_shots(0, 123).empty());
    CHECK(state_csv(StateVector(1), {{0, 4}}) ==
          "basis,real,imaginary,probability,count\n|0>,1,0,1,4\n|1>,0,0,0,0\n");
    CHECK_THROWS(StateVector(-1));
}

TEST_CASE("All examples run and named algorithms produce the advertised results", "[presets]") {
    for (const auto& f : std::filesystem::directory_iterator(QFORGE_PRESETS)) {
        if (f.path().extension() != ".json") continue;
        CAPTURE(f.path().filename().string());
        CHECK(std::abs(run(load_circuit_file(f.path().string()).circuit).norm() - 1) < tol);
    }
    CHECK(run(preset("grover_2")).probability(3) > 1 - tol);
    CHECK(run(preset("phase_kick")).probability(3) > 1 - tol);
    CHECK(run(preset("superdense_coding")).probability(3) > 1 - tol);
    auto tele = preset("teleportation");
    std::erase_if(tele.ops, [](const auto& op) { return op.kind == GateKind::Ry; });
    for (auto& op : tele.ops) op.column += 2;
    tele.add_op({GateKind::H, 0, 0});
    tele.add_op({GateKind::S, 1, 0});
    CHECK(std::abs(compute_qubit_view(run(tele), 2).bloch_y - 1) < tol);
}

TEST_CASE("QFT matches the discrete Fourier matrix up to one global phase", "[presets]") {
    const auto qft = preset("qft_3");
    const auto scale = run(qft).amplitudes()[0];
    CHECK(std::abs(std::norm(scale) - 0.125) < tol);
    for (int x = 0; x < 8; ++x) {
        const auto state = run(qft, x);
        for (int y = 0; y < 8; ++y)
            CHECK(std::abs(state.amplitudes()[y] - scale * std::polar(1., std::numbers::pi * x * y / 4)) <
                  tol);
    }
}

TEST_CASE("Every example survives OpenQASM export and import", "[qasm]") {
    for (const auto& f : std::filesystem::directory_iterator(QFORGE_PRESETS)) {
        if (f.path().extension() != ".json") continue;
        CAPTURE(f.path().filename().string());
        const auto original = load_circuit_file(f.path().string()).circuit;
        const auto copy = circuit_from_qasm(circuit_to_qasm(original));
        CHECK(copy.ops.size() == original.ops.size());
        CHECK(fidelity(run(original), run(copy)) > 1 - tol);
    }
}
