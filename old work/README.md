# QForge — Quantum Simulation & Optimization Workbench

Build a quantum circuit, step through its gates, and see what changes in the state vector. QForge runs locally in C++20 with a 2–12 qubit editor and separate VQE and QAOA studios.

![QForge circuit editor with a three-qubit example, phase dials and the Bloch sphere](docs/main.png)

**Try a phase experiment.** With the default all-zero input and auto-run enabled, open **Bell pair** and click **Pin state**. Select **Z** and click the empty cell in column 03 on q0. Both outcomes still have probability 50%, but fidelity falls to zero. The sign of the second amplitude tells you why. Undo restores fidelity to one.

**Try an angle sweep.** Open **Interference** and select **Angle sweep**. The second Hadamard converts a relative phase into a probability. Click the curve near zero or π to apply that angle. Switch back to **State vector** and sample the result.

![Rotation sweep with the current setting marked in purple](docs/sweep.png)

[Build and run](#build) · [Editor guide](#usage) · [Examples](#presets-20-included) · [Product roadmap](docs/ROADMAP.md)

## Highlights

- **C++20 quantum simulation core** with UI-independent architecture
- **State-vector simulation** with support for 2–12 qubits interactively and 13–14 qubits for benchmarking
- **VQE implementation** for $\text{H}_2$, Pauli Hamiltonians, Ising, and XXZ models
- **QAOA MaxCut implementation** with configurable circuit depth ($p$ layers) and approximation-ratio tracking
- **Analytical parameter-shift gradients** for variational optimization
- **Classical optimizers:** Adam, Momentum GD, Nelder–Mead, and SPSA
- **51 Catch2 test cases** covering simulation and numerical correctness
- **Numerical cross-validation** against exact linear-algebra references
- **State-vector and gate-throughput benchmarks** across 2–14 qubits
- **OpenQASM 2.0 / JSON circuit serialization**
- **Cross-platform CMake build** with macOS, Linux and Windows packaging

---

## Why This Project?

State-vector quantum simulation has exponential computational and memory scaling with qubit count. QForge explores this constraint while implementing the complete quantum-classical optimization workflow in C++20.

The system exposes the full pipeline:

```text
Circuit → State Vector → Hamiltonian Expectation → Quantum Gradient → Classical Optimizer → Convergence
```

Rather than treating the simulator as a black box, each stage is independently inspectable, testable, and benchmarkable.

---

## Architecture

```text
                 QForge
                    │
        ┌───────────┴───────────┐
        │                       │
   Quantum Core              Desktop UI
        │                       │
 ┌──────┼────────┐        Dear ImGui
 │      │        │          + GLFW
Circuit Pauli  Optimizer       │
 │      │        │             │
 └──────┼────────┘             │
        │                      │
        └───────────┬──────────┘
                    │
              VQE / QAOA
                    │
             Benchmarks
             & Validation
```

### Optimization Pipeline

```text
Parameterized Circuit U(θ)
        ↓
Quantum State-Vector Simulator |ψ(θ)⟩
        ↓
Pauli Hamiltonian Expectation ⟨ψ(θ)| H |ψ(θ)⟩
        ↓
Analytical Parameter-Shift Gradient ∇_θ ⟨H⟩
        ↓
Classical Optimizer (Adam / Momentum GD / Nelder–Mead / SPSA)
        ↓
Update Parameters θ ← θ - α·g
        ↓
Run Circuit Again ↺ (Convergence Tracking)
```

### Engine Directory Structure

```text
quantum-core/        Pure C++20 quantum engine (no UI dependencies)
  pauli.hpp/cpp      Pauli operators, Hamiltonian algebra, exact ground state solver
  ansatz.hpp/cpp     Parameterized circuits (2-qubit minimal, HEA, custom, QAOA)
  qaoa.hpp/cpp       MaxCut graph engine, cost Hamiltonians, cut evaluator
  optimizer.hpp/cpp  Parameter-shift gradients, Adam, Momentum GD, Nelder-Mead, SPSA
  vqe.hpp/cpp        VQE & QAOA experiment orchestrator, 2D landscape evaluator
  analysis.hpp/cpp   Fidelity, entanglement, angle sweeps and CSV output
  simulator.hpp/cpp  State vector simulator, step debugger, shot sampling
  circuit.hpp/cpp    Circuit data model, gate ordering, depth/count utilities
  state_vector.hpp/cpp  Complex amplitude array, norm, probability accessors
ui/                  Dear ImGui + GLFW desktop application
  app.cpp            Main application loop, files and editor actions
  workbench.cpp      Circuit grid, playback and state inspection
  vqe_view.cpp       VQE Studio UI, convergence charts, 2D landscape heatmap
  qaoa_view.cpp      QAOA MaxCut Studio UI, graph partition visualizer
tests/               Catch2 test suite
  test_gates.cpp     Gate correctness, simulator, JSON, QASM, Bloch vector
  test_vqe_qaoa.cpp  VQE/QAOA/Pauli/Gradient verification
  test_qasm.cpp      OpenQASM import/export round-trip tests
  benchmark_suite.cpp  Standalone performance benchmark executable
scripts/
  validate_reference.py Pure-Python numerical cross-validation against exact linear algebra references
```

The engine is fully decoupled from Dear ImGui. This means the core is independently testable, benchmarkable, and replaceable with any alternative frontend. The UI communicates with the quantum core through explicit simulation and optimization interfaces, allowing the computational engine to be tested and benchmarked independently of rendering.

---

## Core Capabilities

### 1. Interactive State-Vector Simulation (2–12 Qubits)
* Step-by-step gate execution, Bloch sphere projections, complex amplitude accessors, multi-shot sampling, and OpenQASM / JSON import/export.

### 2. Variational Quantum Eigensolver (VQE) Studio
* **Ground-state estimation for $\text{H}_2$ ($\text{STO-3G}$ minimal-basis Hamiltonian)** and configurable Pauli Hamiltonians including $X \otimes X + Z \otimes Z$, Transverse-Field Ising, and Heisenberg XXZ models.
* Custom Pauli string parser (`c_k · P_k`).
* Parameterized ansätze: 2-qubit minimal $[R_y \rightarrow \text{CNOT} \rightarrow R_y]$, Hardware-Efficient Ansatz (HEA), and custom circuit binding.
* Real-time convergence plot with exact theoretical eigenvalue baseline ($E_0$).
* 2D parameter energy landscape heatmap with animated optimizer trajectory path.

### 3. QAOA MaxCut Studio
* Combinatorial graph optimization on Triangle, 4-Cycle Square, Bowtie, and 3-Regular graphs.
* Parameterized cost unitary $e^{-i\gamma H_C}$ and mixer unitary $e^{-i\beta H_M}$ compilation ($p$ layers).
* Interactive 2D graph visualizer with partition color-coding and cut edge highlighting.
* Optimal solution ranking and approximation ratio $\alpha = \langle C \rangle / C_{\text{max}}$ tracking.

### 4. Analytical Parameter-Shift Gradients
Single rotations with a Pauli generator use the following shift rule. QAOA shifts one physical rotation at a time and sums derivatives with the appropriate edge weights and mixer factors. Controlled rotations in custom VQE circuits use an additional pair of shifts at ±π.
$$\frac{\partial \langle H \rangle}{\partial \theta_k} = \frac{\langle H \rangle_{\theta_k + \pi/2} - \langle H \rangle_{\theta_k - \pi/2}}{2}$$

### 5. Classical Optimization
Multiple optimization algorithms implemented in pure C++:
* **Adam** (Adaptive Moment Estimation)
* **Momentum Gradient Descent**
* **Nelder-Mead** Simplex (derivative-free)
* **SPSA** (Simultaneous Perturbation Stochastic Approximation)

### 6. Validation & Benchmarking
* Validated against exact linear algebra & analytical reference results.
* Benchmarked for state-vector scaling, gate throughput, and optimization step rate.

---

## Numerical Validation

QForge validates numerical behavior using three complementary approaches:

1. **Analytical / exact references** for known quantum states and small Hamiltonians.
2. **Automated regression tests** covering gates, state normalization, expectation values, gradients, VQE, QAOA, and serialization.
3. **Independent Python cross-validation** (`scripts/validate_reference.py`) against exact linear-algebra formulations.

Representative validation includes:
- Parameter-shift gradient accuracy
- VQE convergence against exact ground-state energies
- QAOA MaxCut objective values against known optimal cuts
- State-vector normalization stability
- JSON / OpenQASM round-trip consistency

---

## Tests

The test suite contains **51 Catch2 test cases**, covering:

- Gate and state-vector correctness
- State normalization stability
- Simulator step-through execution
- JSON and OpenQASM round-trip serialization
- Bloch-vector calculations
- Pauli expectation values
- Parameter-shift gradient accuracy
- VQE convergence on $XX+ZZ$ and $\text{H}_2$
- QAOA MaxCut approximation ratios on Triangle and 4-Cycle graphs

```bash
cmake --build build --target qsim_tests
ctest --test-dir build --output-on-failure
# Or directly:
./build/tests/qsim_tests
```

---

## Benchmark Highlights

Run `./build/tests/qsim_benchmarks` on your machine. Timings depend on the machine and compiler. The benchmark now counts completed optimizer iterations, including early stops.

With the fixed starts in `tests/test_vqe_qaoa.cpp`, the four-cycle MaxCut example achieved approximation ratios of 0.750000 at one layer and 0.999992 at two layers. These numbers are specific to this graph and initialization.

## Historical benchmark results

The following allocation and throughput measurements come from the original release on an Intel Core i3-1215U with 16 GB RAM, MinGW GCC 13.1, Release build. They predate the current editor and optimizer changes.

### 1. State-Vector Memory & Allocation Time

| Qubits | State-Vector Dimension ($2^N$) | Memory Overhead | Reset / Alloc Time ($\mu$s) |
|:------:|:------------------------------:|:---------------:|:--------------------------:|
| 2 | 4 | 64 B | 62.4 $\mu$s |
| 4 | 16 | 256 B | 1.9 $\mu$s |
| 6 | 64 | 1.0 KB | 3.3 $\mu$s |
| 8 | 256 | 4.0 KB | 9.2 $\mu$s |
| 10 | 1,024 | 16.0 KB | 40.5 $\mu$s |
| 12 | 4,096 | 65.5 KB | 226.1 $\mu$s |
| 13 | 8,192 | 131.1 KB | 460.7 $\mu$s |
| 14 | 16,384 | 262.1 KB | 964.2 $\mu$s |

### 2. Quantum Gate Throughput

| Qubits | Gate Type | Total Gates | Execution Time (ms) | Throughput (Mops/s) |
|:------:|:---------:|:-----------:|:------------------:|:-------------------:|
| 2 | Hadamard (1q) | 50,000 | 73.16 ms | 0.683 Mops/s |
| 2 | CNOT (2q) | 50,000 | 5.55 ms | 9.017 Mops/s |
| 4 | Hadamard (1q) | 50,000 | 243.44 ms | 0.205 Mops/s |
| 4 | CNOT (2q) | 50,000 | 32.85 ms | 1.522 Mops/s |
| 8 | Hadamard (1q) | 50,000 | 3,956.27 ms | 0.013 Mops/s |
| 8 | CNOT (2q) | 50,000 | 353.33 ms | 0.142 Mops/s |
| 10 | CNOT (2q) | 5,000 | 103.66 ms | 0.048 Mops/s |
| 12 | CNOT (2q) | 500 | 33.87 ms | 0.015 Mops/s |

---

## Current Limitations

- State-vector simulation scales exponentially as $\mathcal{O}(2^N)$.
- Interactive circuit editing is capped at 12 qubits for usability.
- 13–14 qubit execution is intended for benchmark and optimization workloads.
- The current simulator is a classical state-vector simulator and does not execute circuits on physical quantum hardware.
- Noise and density-matrix simulation are outside the current scope.

---

## Performance

| Qubit count | Intended workload | State-vector dimension |
|------------|-------------------|-----------------------:|
| 2–10 | Interactive circuit simulation | 4 – 1,024 |
| 11–12 | Interactive simulation with filtering | 2,048 – 4,096 |
| 13–14 | Benchmark / optimization workloads | 8,192 – 16,384 |

> These results are workload-specific and are intended to demonstrate scaling characteristics and provide reproducible reference measurements rather than represent peak simulator performance. The circuit editor GUI is intentionally capped at 12 qubits.

---

## Design Goals

- **Separation of concerns** — quantum computation is independent of the UI.
- **Numerical correctness** — algorithms are verified against analytical and exact reference results.
- **Reproducibility** — benchmark workloads and optimization experiments can be rerun consistently.
- **Observability** — intermediate quantum states, optimization trajectories, and convergence behavior are exposed visually.
- **Extensibility** — new gates, ansätze, Hamiltonians, optimizers, and frontends can be added without coupling them to the UI.

---

## Requirements

- macOS with Apple command-line tools, Linux or Windows 10/11
- CMake ≥ 3.20
- C++20 compiler (g++ 11+, Clang 13+, or MSVC 2022)

Dependencies are **vendored in `third_party/`** (Dear ImGui, GLFW 3.4, Catch2 3.5.2, nlohmann/json).

System packages needed for OpenGL/GLFW windowing on Debian/Linux:

```bash
sudo apt install build-essential cmake git libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev libwayland-dev libxkbcommon-dev wayland-protocols zenity
```

---

## Build

From the repository root, run the following commands.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

For engine-only development, add `-DQSIM_BUILD_UI=OFF` when configuring CMake.

## Run

- macOS — `open build/ui/QForge.app`. Run `./scripts/package-macos.sh` to test and create an ad-hoc signed app and ZIP in `dist/` for local use. The script builds for the host architecture and does not notarize the result.
- Linux — `./build/ui/quantum-lab`. Install Zenity for native file dialogs.
- Windows — launch `quantum-lab.exe` in `build/ui` or the active configuration folder.

The executable accepts an optional path to a preset directory. The default examples and fonts are bundled with the app.

## Usage

- **Build.** Start from the editable Entangled trio example or click **+ New**. Pick a gate and click its cell. For controlled gates, click the control wires and then the target in the same column. Escape cancels pending placement.
- **Edit.** Click a placed rotation or U gate to edit its angles in radians. Right-click to delete. Use Undo and Redo, or Cmd/Ctrl+Z and Cmd/Ctrl+Shift+Z. Shrinking the register removes gates on discarded wires and can be undone.
- **Inspect.** Reset returns to the input state. Back and Step move one operation at a time. Clicking a column jumps past every gate in it. Run finishes the circuit or starts a fresh run at the end. Click a wire label to inspect its qubit and drag the Bloch sphere to rotate the view.
- **Compare.** Pin a state before making changes. Fidelity is the squared magnitude of the inner product. Purple markers show the pinned probabilities. A change in register size clears the reference. Entanglement is the entropy in bits of the inspected qubit versus the rest of the pure register.
- **Sample.** Choose 1–100,000 shots. The seed repeats a batch for the same displayed state and build. Gold markers show sampled frequencies. With collapse enabled, M picks one trajectory. Sampling that state does not replay intermediate measurements for each shot, and the sample seed does not control earlier collapses.
- **Sweep.** Select a gate and readout wire. The chart evaluates the whole circuit at 65 settings from −2π to 2π. Only the first angle changes. Disable measurement collapse for circuits containing M. Click a point to apply it, or use **Copy CSV** for the sweep data. The state table has its own CSV export including all basis states and any sampled counts.
- **Save.** Use **File → Export JSON** to keep the circuit layout or **Save as Preset** to add a reusable example. Export before opening a different circuit, starting a new one or quitting. The app does not autosave the working circuit. Initial preparation, pinned states and samples are separate from circuit files.
- **Optimize.** Run either optimization studio and use **Open best circuit** to inspect its result. Use all-zero preparation to reproduce the optimizer’s input. A VQE editor circuit must have a parameterized gate and match the Hamiltonian register size.

### Conventions

| Topic | Convention |
|-------|------------|
| Initial state | \|0…0⟩ |
| Bit order | q0 = MSB ( \|10⟩ → index 2 for 2 qubits ) |
| Barriers | Visual only — no simulation effect |
| Measurement | Shows probabilities; no wavefunction collapse by default |

---

## Presets (20 included)

### Circuit Algorithms

| File | Description |
|------|-------------|
| `entangled_trio.json` | Three-qubit phase and entanglement example |
| `interference.json` | Phase sweep with a correlated readout |
| `bell_phi_plus.json` | Bell \|Φ+⟩ state |
| `superposition.json` | H on q0 — single-qubit superposition |
| `phase_kick.json` | H–CZ–H phase kickback demo |
| `swap_test.json` | X + SWAP |
| `entangle_y.json` | Bell state + Y on q1 |
| `ghz_3.json` | 3-qubit GHZ state |
| `teleportation.json` | Coherent teleportation with controlled corrections |
| `superdense_coding.json` | Superdense coding protocol |
| `qft_3.json` | 3-qubit Quantum Fourier Transform |
| `grover_2.json` | 2-qubit Grover's search |
| `deutsch_jozsa.json` | Deutsch-Jozsa algorithm |
| `bernstein_vazirani.json` | Bernstein-Vazirani algorithm |

### VQE Presets

| File | Description |
|------|-------------|
| `vqe_xx_zz.json` | VQE on X⊗X + Z⊗Z Hamiltonian |
| `vqe_h2_molecule.json` | Starting circuit for the H₂ VQE model |
| `vqe_ising_model.json` | VQE on Transverse-Field Ising model |
| `vqc_demo.json` | Generic parameterized variational circuit |

### QAOA Presets

| File | Description |
|------|-------------|
| `qaoa_maxcut_triangle.json` | QAOA MaxCut on triangle graph (3 nodes) |
| `qaoa_maxcut_4cycle.json` | QAOA MaxCut on 4-cycle square graph |

---

## JSON Circuit Format

```json
{
  "version": 1,
  "num_qubits": 2,
  "description": "optional",
  "operations": [
    { "gate": "H", "column": 0, "qubit": 0 },
    { "gate": "CNOT", "column": 1, "qubit": 0, "qubit2": 1 }
  ]
}
```

Supported gates: `I H X Y Z S T Sdg Tdg Rx Ry Rz U CNOT CZ SWAP CCX CRx CRy CRz Barrier Measure`

Parametric gates use `"param1"` (angle in radians); `U` also accepts `"param2"` (φ) and `"param3"` (λ).

---

## OpenQASM 2.0 Support

QForge supports a subset of OpenQASM 2.0 with one register `q`, optional matching classical register `c`, and the `qelib1.inc` include. It reads and writes the editor gate set including `u3`, `ccx`, controlled rotations and individual `measure q[i] -> c[i]` markers. The importer accepts decimal angles and common constants such as `pi/2` and `-pi/4`. It reports unsupported instructions with their line number.

Export serializes gates in execution order. Import assigns each instruction a column and treats barriers as visual markers. External QASM tools vary in their support for gate aliases such as `crx` and `cry`. The tests cover QForge round trips for all bundled examples. Use JSON to preserve parallel columns.

---

## Portable Release

### Linux x86_64

Build the portable tarball.

```bash
./scripts/package-linux.sh 0.1.0
```

Output: `dist/QuantumCircuitLab-0.1.0-linux-x86_64.tar.gz`

Recipients extract and run:

```bash
tar xzf QuantumCircuitLab-0.1.0-linux-x86_64.tar.gz
cd QuantumCircuitLab-0.1.0-linux-x86_64
./run.sh
```

### Windows x64

**On Windows** (CMake + MinGW or Visual Studio):

```powershell
.\scripts\package-windows.ps1 0.1.0
```

Output: `dist/QuantumCircuitLab-0.1.0-win64.zip`

---

## Tech Stack

| Component | Technology |
|---|---|
| Language | C++20 |
| Quantum engine | Custom state-vector simulator |
| GUI | Dear ImGui + GLFW + OpenGL 3.3 |
| Serialization | nlohmann/json |
| Testing | Catch2 v3.5.2 + CTest |
| Build | CMake 3.20+ |
| Validation | Pure Python / analytical exact references |
| Packaging | macOS app and ZIP, Linux tarball, Windows ZIP |

Dear ImGui + GLFW were selected to keep the desktop application lightweight and self-contained while maintaining a clear separation from the C++ simulation core.

---

## License

Educational / portfolio use. Extend freely.
