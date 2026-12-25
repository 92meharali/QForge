#include "runner.hpp"

#include "qsim/code_io.hpp"
#include "qsim/analysis.hpp"
#include "qsim/formula.hpp"
#include "qsim/gates.hpp"
#include "qsim/json_io.hpp"
#include "qsim/qasm_io.hpp"
#include "qsim/simulator.hpp"

#include <algorithm>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <thread>

using namespace qsim;

namespace {
StateVector final_state(const Circuit& circuit) {
    Simulator sim(circuit.num_qubits);
    sim.load_circuit(circuit);
    sim.run_all();
    return sim.state();
}

// Equal up to a phase that nothing can observe.
double overlap(const Circuit& a, const Circuit& b) {
    const auto x = final_state(a), y = final_state(b);
    if (x.size() != y.size()) return 0;
    Complex sum = 0;
    for (std::size_t i = 0; i < x.size(); ++i) sum += std::conj(x.amplitudes()[i]) * y.amplitudes()[i];
    return std::abs(sum);
}

// These tests need a Python with both libraries, given by QFORGE_TEST_PYTHON.
const char* python() { return std::getenv("QFORGE_TEST_PYTHON"); }

std::shared_ptr<runner::Job> finish(std::shared_ptr<runner::Job> job) {
    while (!job->done) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    return job;
}

std::shared_ptr<runner::Job> run(const std::string& code, Framework framework) {
    return finish(runner::run(code, framework, python(), std::filesystem::temp_directory_path() / "qforge-none"));
}

CircuitOp when(CircuitOp op, int mask, int ones) {
    op.if_mask = mask;
    op.if_ones = ones;
    return op;
}

// Teleportation with real measurements, and a last gate that depends on both.
Circuit teleport() {
    Circuit c;
    c.num_qubits = 3;
    c.ops = {{GateKind::Ry, 0, 0, -1, -1, 0.7, 0, 0, 1},  {GateKind::H, 1, 1, -1, -1, 0, 0, 0, 2},
             {GateKind::CNOT, 2, 1, 2, -1, 0, 0, 0, 3},   {GateKind::CNOT, 3, 0, 1, -1, 0, 0, 0, 4},
             {GateKind::H, 4, 0, -1, -1, 0, 0, 0, 5},     {GateKind::Measure, 5, 0, -1, -1, 0, 0, 0, 6},
             {GateKind::Measure, 5, 1, -1, -1, 0, 0, 0, 7}, when({GateKind::X, 6, 2, -1, -1, 0, 0, 0, 8}, 2, 2),
             when({GateKind::Z, 7, 2, -1, -1, 0, 0, 0, 9}, 1, 1), when({GateKind::Sdg, 8, 2, -1, -1, 0, 0, 0, 10}, 3, 1)};
    return c;
}

// Two gates in a block of their own, with free gates around them.
Circuit boxed() {
    Circuit c;
    c.num_qubits = 3;
    c.blocks = {{"Outer"}, {"Inner", 0}};
    c.ops = {{GateKind::H, 0, 0, -1, -1, 0, 0, 0, 1}, {GateKind::H, 0, 2, -1, -1, 0, 0, 0, 2}, {GateKind::X, 0, 0, -1, -1, 0, 0, 0, 3},
             {GateKind::CNOT, 0, 0, 1, -1, 0, 0, 0, 4}, {GateKind::T, 0, 2, -1, -1, 0, 0, 0, 5}, {GateKind::H, 0, 1, -1, -1, 0, 0, 0, 6}};
    for (int i = 0; i < 6; ++i) c.ops[i].column = i;
    for (int i : {2, 3, 5}) c.ops[i].block = i == 5 ? 0 : 1;
    return c;
}
}  // namespace

TEST_CASE("A gate runs only for the measurement it depends on", "[condition]") {
    auto circuit = teleport();
    CHECK(condition_problem(circuit).empty());
    circuit.ops.pop_back();
    CHECK(std::abs(final_state(circuit).prob_qubit_zero(2) - std::pow(std::cos(0.35), 2)) < 1e-12);
    // With real random outcomes the state still arrives every time.
    for (int i = 0; i < 20; ++i) {
        Simulator sim(3);
        sim.set_collapse_on_measure(true);
        sim.load_circuit(circuit);
        sim.run_all();
        CHECK(std::abs(compute_qubit_view(sim.state(), 2).bloch_x - std::sin(0.7)) < 1e-9);
    }
    CHECK(measured_before(circuit, circuit.ops[7]) == 3);

    circuit.add_op({GateKind::H, 9, 1, -1, -1, 0, 0, 0, 11});
    CHECK(condition_problem(circuit).empty());
    circuit.ops.pop_back();
    circuit.remove_op(7);
    CHECK(condition_problem(circuit) == "A gate depends on q1, so measure q1 before it.");
}

TEST_CASE("Conditions survive every file format", "[condition]") {
    const auto circuit = teleport();
    CHECK(overlap(circuit, circuit_from_json(circuit_to_json(circuit))) > 1 - 1e-9);
    CHECK_THROWS(circuit_to_qasm(circuit));  // OpenQASM 2 has no way to test two bits
    auto simple = circuit;
    simple.ops.pop_back();
    const auto copy = circuit_from_qasm(circuit_to_qasm(simple));
    CHECK(copy.ops.at(7).if_mask == 2);
    CHECK(overlap(simple, copy) > 1 - 1e-9);
    CHECK_THROWS(circuit_from_qasm("qreg q[2]; creg c0[1]; if(c0==1) x q[1];"));  // never measured
}

TEST_CASE("Closed blocks play as one step and can be opened", "[blocks]") {
    const auto closed = packed(boxed());
    CHECK(closed.steps().size() == 4);
    CHECK(closed.num_columns() == 2);
    CHECK(overlap(boxed(), closed) > 1 - 1e-9);
    CHECK(closed.op_at(1, 1)->block >= 0);
    auto open = closed;
    open.blocks[0].open = true;
    open = packed(open);
    CHECK(open.steps().size() == 5);
    open.blocks[1].open = true;
    open = packed(open);
    CHECK(open.steps().size() == 6);
    CHECK(overlap(closed, open) > 1 - 1e-9);
    CHECK(circuit_key(open) == circuit_key(closed));
    CHECK(overlap(open, circuit_from_json(circuit_to_json(open))) > 1 - 1e-9);

    // A gate placed in the middle has to stay in the middle.
    for (auto& op : open.ops) op.column *= 2;
    open.add_op({GateKind::H, 3, 0, -1, -1, 0, 0, 0, 7});
    auto shut = open;
    for (auto& block : shut.blocks) block.open = false;
    shut = packed(shut);
    CHECK(shut.blocks[0].open);
    CHECK(overlap(open, shut) > 1 - 1e-9);
}

TEST_CASE("Angle formulas are worked out", "[formula]") {
    CHECK(std::abs(evaluate("-2*(-3.5 + k0)**2/k1 - 1e-1", {1.5, 4}) + 2.1) < 1e-12);
    CHECK(std::abs(evaluate("sin(pi/2) + sqrt(k0)", {4}) - 3) < 1e-12);
    for (const char* bad : {"", "k1", "2 +", "(1", "system(1)", "1 2", "1/0", "k99999999999"}) {
        CAPTURE(bad);
        CHECK_THROWS_AS(evaluate(bad, {1}), std::invalid_argument);
    }
}

TEST_CASE("Circuits become Qiskit and PennyLane code", "[code]") {
    Circuit circuit;
    circuit.num_qubits = 2;
    circuit.ops = {{GateKind::H, 0, 0, -1, -1, 0, 0, 0, 1},
                   {GateKind::CRy, 1, 0, 1, -1, 3 * 3.14159265358979323846 / 4, 0, 0, 2},
                   {GateKind::Rx, 2, 1, -1, -1, 0.1, 0, 0, 3},
                   {GateKind::Tdg, 3, 1, -1, -1, 0, 0, 0, 4},
                   {GateKind::Barrier, 4, 0, -1, -1, 0, 0, 0, 5},
                   {GateKind::Barrier, 4, 1, -1, -1, 0, 0, 0, 6},
                   {GateKind::Measure, 5, 1, -1, -1, 0, 0, 0, 7}};
    CHECK(circuit_to_code(circuit, Framework::Qiskit) == R"(from math import pi
from qiskit import QuantumCircuit

qc = QuantumCircuit(2, 2)
qc.h(0)
qc.cry(3 * pi / 4, 0, 1)
qc.rx(0.1, 1)
qc.tdg(1)
qc.barrier(0, 1)
qc.measure(1, 1)
)");
    CHECK(circuit_to_code(circuit, Framework::PennyLane) == R"(from math import pi
import pennylane as qml

dev = qml.device("default.qubit", wires=2)

@qml.qnode(dev)
def circuit():
    qml.Hadamard(wires=0)
    qml.CRY(3 * pi / 4, wires=[0, 1])
    qml.RX(0.1, wires=1)
    qml.adjoint(qml.T(wires=1))
    qml.Barrier(wires=[0, 1])
    qml.measure(1)
    return qml.probs(wires=range(2))
)");
}

TEST_CASE("Packing keeps the order and never overlaps", "[code]") {
    Circuit circuit;
    circuit.num_qubits = 3;
    circuit.ops = {{GateKind::H, 0, 0, -1, -1, 0, 0, 0, 1},   {GateKind::H, 1, 1, -1, -1, 0, 0, 0, 2},
                   {GateKind::CNOT, 2, 0, 2, -1, 0, 0, 0, 3}, {GateKind::X, 3, 1, -1, -1, 0, 0, 0, 4},
                   {GateKind::Barrier, 4, 0, -1, -1, 0, 0, 0, 5}, {GateKind::Barrier, 5, 1, -1, -1, 0, 0, 0, 6}};
    const auto out = packed(circuit);
    std::vector<int> columns;
    for (const auto& op : out.ops) columns.push_back(op.column);
    CHECK(columns == std::vector<int>{0, 0, 1, 2, 3, 3});
    CHECK(overlap(circuit, out) > 1 - 1e-9);
}

TEST_CASE("Every example survives the trip through real Python", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    for (const auto framework : {Framework::Qiskit, Framework::PennyLane})
        for (const auto& file : std::filesystem::directory_iterator(QFORGE_PRESETS)) {
            if (file.path().extension() != ".json") continue;
            const auto circuit = load_circuit_file(file.path().string()).circuit;
            CAPTURE(file.path().filename().string(), runner::library(framework));
            const auto job = run(circuit_to_code(circuit, framework), framework);
            CAPTURE(job->error, job->line);
            REQUIRE(job->error.empty());
            CHECK(job->circuit.gate_count() == circuit.gate_count());
            CHECK(overlap(circuit, job->circuit) > 1 - 1e-9);
        }
}

TEST_CASE("Loops, larger gates and chosen circuits work in Qiskit", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    const auto job = run(R"(
from qiskit import QuantumCircuit
from qiskit.circuit.library import QFTGate
helper = QuantumCircuit(1)
qc = QuantumCircuit(3)
qc.reset(0)
for i in range(3):
    qc.h(i)
qc.p(0.3, 1)
qc.mcx([0, 1], 2)
qc.append(QFTGate(3), range(3))
qc.measure_all()
print("hello")
)", Framework::Qiskit);
    CAPTURE(job->error);
    REQUIRE(job->error.empty());
    CHECK(job->output == "hello\n");
    CHECK(job->note == "Showing qc. Also in your code: helper.");
    CHECK(job->version.starts_with("Qiskit "));
    CHECK(job->circuit.num_qubits == 3);
    CHECK(std::count_if(job->circuit.ops.begin(), job->circuit.ops.end(), [](const auto& op) { return op.kind == GateKind::Measure; }) == 3);
}

TEST_CASE("PennyLane circuits with arguments, templates and training work", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    const auto called = run(R"(
import pennylane as qml
from pennylane import numpy as np
dev = qml.device("default.qubit", wires=["a", "b"])
@qml.qnode(dev)
def model(x):
    qml.Rot(x, 0.2, 0.3, wires="a")
    qml.PhaseShift(0.4, wires="b")
    qml.IsingXX(0.7, wires=["a", "b"])
    return qml.expval(qml.PauliZ("a"))
x = np.array(0.5, requires_grad=True)
opt = qml.GradientDescentOptimizer(0.1)
for _ in range(3):
    x = opt.step(model, x)
model(0.5)
)", Framework::PennyLane);
    CAPTURE(called->error);
    REQUIRE(called->error.empty());
    Circuit same;
    same.num_qubits = 2;
    // Rot is RZ, RY, RZ. IsingXX is CNOT, RX, CNOT.
    same.ops = {{GateKind::Rz, 0, 0, -1, -1, 0.5, 0, 0, 1},    {GateKind::Ry, 1, 0, -1, -1, 0.2, 0, 0, 2},
                {GateKind::Rz, 2, 0, -1, -1, 0.3, 0, 0, 3},    {GateKind::CNOT, 3, 0, 1, -1, 0, 0, 0, 4},
                {GateKind::Rx, 4, 0, -1, -1, 0.7, 0, 0, 5},    {GateKind::CNOT, 5, 0, 1, -1, 0, 0, 0, 6}};
    CHECK(overlap(same, called->circuit) > 1 - 1e-9);

    // Never called with values, so the inputs become sliders.
    const auto open = run("import pennylane as qml\n@qml.qnode(qml.device('default.qubit', wires=1))\n"
                          "def circuit(x, y):\n    qml.RX(2 * x + y[1], wires=0)\n    return qml.state()\n", Framework::PennyLane);
    CAPTURE(open->error);
    REQUIRE(open->circuit.knobs.size() == 2);
    CHECK(open->circuit.knobs[0].name == "x");
    CHECK(open->circuit.knobs[1].name == "y[1]");
    auto moved = open->circuit;
    moved.knobs[0].value = 0.3;
    moved.knobs[1].value = 0.1;
    apply_knobs(moved);
    CHECK(std::abs(moved.ops[0].param1 - 0.7) < 1e-9);

    const auto many = run("import pennylane as qml, numpy as np\n@qml.qnode(qml.device('default.qubit', wires=1))\n"
                          "def circuit(x):\n    qml.RX(x, wires=0)\n    return qml.state()\ncircuit(np.array([0.2, 0.4, 0.6]))\n",
                          Framework::PennyLane);
    CAPTURE(many->error);
    CHECK(many->note == "Showing the first of 3 inputs.");
    CHECK(std::abs(many->circuit.ops.at(0).param1 - 0.2) < 1e-9);
}

TEST_CASE("Problems in the code are explained", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    const std::string start = "from qiskit import QuantumCircuit\n";
    auto job = run(start + "qc = QuantumCircuit(2)\nqc.h(5)\n", Framework::Qiskit);
    CHECK(job->line == 3);
    CHECK(job->error.starts_with("CircuitError"));
    job = run(start + "qc = QuantumCircuit(2\n", Framework::Qiskit);
    CHECK(job->line == 2);
    CHECK(job->error.starts_with("SyntaxError"));
    job = run("x = 1\n", Framework::Qiskit);
    CHECK(job->error.starts_with("No circuit found."));
    job = run(start + "qc = QuantumCircuit(21)\n", Framework::Qiskit);
    CHECK(job->error == "This circuit has 21 qubits. QForge can draw up to 20.");
    job = run(start + "qc = QuantumCircuit(1, 1)\nqc.h(0)\nqc.measure(0, 0)\nqc.h(0)\n", Framework::Qiskit);
    CHECK(job->error.empty());
    CHECK(job->circuit.ops.size() == 3);
    job = run(start + "qc = QuantumCircuit(1)\nqc.cnot(0, 0)\n", Framework::Qiskit);
    CHECK(job->error == "cnot is now called cx.");
    CHECK(job->line == 3);
    job = run("from qiskit import execute\n", Framework::Qiskit);
    CHECK(job->error.starts_with("execute was removed in Qiskit 1.0."));
    job = run("import qiskit_nature\n", Framework::Qiskit);
    CHECK(job->packages == std::vector<std::string>{"qiskit-nature"});
    job = run("import qiskit_natur\n", Framework::Qiskit);
    CHECK(job->error == "qiskit_natur isn't installed.");
    CHECK(job->packages.empty());
}

TEST_CASE("Gates that depend on a measurement come through both libraries", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    const auto circuit = teleport();
    for (const auto framework : {Framework::Qiskit, Framework::PennyLane}) {
        const auto job = run(circuit_to_code(circuit, framework), framework);
        CAPTURE(job->error);
        REQUIRE(job->error.empty());
        CHECK(overlap(circuit, job->circuit) > 1 - 1e-9);
        CHECK(std::count_if(job->circuit.ops.begin(), job->circuit.ops.end(), [](const auto& op) { return op.if_mask != 0; }) == 3);
    }
}

TEST_CASE("An opened block keeps later gates outside, so it can close again", "[code]") {
    Circuit circuit(3);
    circuit.blocks.push_back({"Part", -1, false});
    int id = 1;
    auto add = [&](GateKind kind, int qubit, int qubit2, int column, int block) {
        CircuitOp op;
        op.id = id++;
        op.kind = kind;
        op.qubit = qubit;
        op.qubit2 = qubit2;
        op.column = column;
        op.block = block;
        circuit.ops.push_back(op);
    };
    add(GateKind::H, 0, -1, 0, 0);
    add(GateKind::CNOT, 1, 2, 0, 0);
    add(GateKind::H, 1, -1, 0, 0);
    add(GateKind::T, 1, -1, 0, 0);
    for (int q = 0; q < 3; ++q) add(GateKind::Measure, q, -1, 1, -1);

    auto opened = circuit;
    opened.blocks[0].open = true;
    opened = packed(opened);
    for (const auto& op : opened.ops)
        if (op.kind == GateKind::Measure) CHECK(op.column == 3);
    CHECK(circuit_key(opened) == circuit_key(circuit));
    opened.blocks[0].open = false;
    opened = packed(opened);
    CHECK_FALSE(opened.blocks[0].open);
    CHECK(opened.num_columns() == 2);
}

TEST_CASE("Larger gates arrive as closed blocks and parameters as sliders", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    const auto job = run(R"(
from qiskit import QuantumCircuit
from qiskit.circuit import Parameter
from qiskit.circuit.library import QFTGate
a, b = Parameter("θ"), Parameter("b")
qc = QuantumCircuit(3)
qc.h(0)
qc.append(QFTGate(3), range(3))
qc.rx(a * b + 1, 0)
qc.cp(a, 0, 1)
)", Framework::Qiskit);
    CAPTURE(job->error);
    REQUIRE(job->error.empty());
    auto circuit = job->circuit;
    CHECK(circuit.blocks.at(0).name == "QFT");
    CHECK(circuit.steps().size() == 4);
    CHECK(circuit.num_columns() == 4);
    auto opened = circuit;
    for (auto& block : opened.blocks) {
        block.open = true;
        opened = packed(opened);
        CHECK(circuit_key(opened) == circuit_key(circuit));
        CHECK(overlap(opened, circuit) > 1 - 1e-9);
    }
    const int theta = circuit.knobs.at(0).name == "theta" ? 0 : 1;
    CHECK(circuit.knobs.at(theta).name == "theta");
    circuit.knobs[theta].value = 0.5;
    circuit.knobs[1 - theta].value = 3;
    apply_knobs(circuit);
    const auto rx = std::find_if(circuit.ops.begin(), circuit.ops.end(), [](const auto& op) { return op.kind == GateKind::Rx; });
    CHECK(std::abs(rx->param1 - 2.5) < 1e-9);
}

TEST_CASE("Code that never ends can be stopped", "[code][python]") {
    if (!python()) SKIP("QFORGE_TEST_PYTHON is not set");
    const auto job = runner::run("while True: pass\n", Framework::Qiskit, python(), {});
    while (job->phase != runner::Phase::Running && !job->done) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    std::this_thread::sleep_for(std::chrono::milliseconds(200));
    job->stop = true;
    const auto asked = std::chrono::steady_clock::now();
    finish(job);
    CHECK(job->error == "Stopped.");
    CHECK(std::chrono::steady_clock::now() - asked < std::chrono::seconds(2));
}
