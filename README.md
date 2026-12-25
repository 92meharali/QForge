# QForge

QForge is a desktop quantum circuit simulator. You build a circuit, step through it, and see the chances, phases and Bloch sphere change. It also turns Qiskit and PennyLane code into a circuit, and back again.

The previous version of this project is kept in [`old work`](old%20work/).

![The circuit editor, with the gate list, the circuit, the chances and the Bloch sphere](docs/screens/circuit.png)

## What it does

- Draw a circuit of 2 to 20 qubits and run it, step through it, or jump to any column.
- See every result, its chance and its phase, plus a Bloch sphere for each qubit.
- Walk through a circuit with the Wizard guide, one gate at a time.
- Write Qiskit or PennyLane code and turn it into a circuit. Gates that depend on a measurement, large blocks such as a QFT, and open parameters all come through.
- Add gate error, so the chances look more like a real machine.
- Search for a ground-state energy with VQE, or a graph cut with QAOA.
- Keep optional profiles on this computer. The app works without an account.

## The circuit editor

The left side is the gate list. Pick a gate and click a cell. For a controlled gate, click the control and then the target. The right side shows the chance of reading 1 on each qubit, and the Bloch sphere of the qubit you are inspecting.

**Run** finishes the circuit. **Step** and **Back** move one gate at a time. **Reset** returns to the start. The slider under the circuit jumps to any step.

Use **−** and **+** to change the number of qubits, from 2 to 20. **Undo** and **Redo** take back edits. Right-click a gate to delete it. Click a rotation gate to change its angle.

![Light mode of the same circuit](docs/screens/light.png)

The sun or moon button at the top switches between dark and light. The choice is remembered.

### Chances, phases and samples

The table lists each possible result. The first digit is q0. The bar is the chance, and its colour is the phase. States at 0% fold into one line, which opens with a click.

**Sample** runs the circuit many times and marks the counts on the bars. **Pin state** keeps the current state so you can compare a later one. **Copy CSV** copies the table.

![Sampled counts marked on the chance bars](docs/screens/sample.png)

### Angle sweep

**Angle sweep** changes one angle from −2π to 2π and plots the chance of reading 1. Click a point on the curve to use that angle.

![An angle sweep of the interference example](docs/screens/sweep.png)

### All qubits

**All qubits** shows a Bloch sphere for every qubit, and how entangled each one is with the rest.

![Bloch spheres for all three qubits](docs/screens/qubits.png)

### Setup

**Setup** holds the start state, whether the circuit runs after every edit, measurement collapse, gate error, the amplitude column, and the sampling seed.

![The Setup menu](docs/screens/setup.png)

**Gate error** is the chance that a gate leaves a random X, Y or Z mistake on each qubit it touched. At 8% the chances spread out, the phases disappear, and the qubit is marked as mixed.

![The same circuit with 8% gate error](docs/screens/noise.png)

### Measurement

By default a measurement shows the chances and does not pick one answer. If a later gate uses that qubit again, QForge follows every possible answer. The table then hides the phases, because there is no single state. If there are too many answers to keep exactly, later measurements are sampled and the table says so.

![H, Measure, H ends at 50% and 50%](docs/screens/reuse.png)

Turn on **Collapse on measure** in Setup to pick one answer at random, the way one run of a real machine would.

## Examples

**Examples** opens the 20 built-in circuits, grouped as Basics, Algorithms and Research. Each card has a **Guide** button. Search finds one by name. Circuits you save yourself appear under **Mine**.

![The examples browser](docs/screens/examples.png)

| Example | What it shows |
| --- | --- |
| Bell pair | Two qubits that always agree when you measure them |
| GHZ state | Three qubits linked the same way |
| Superposition | H on q0 |
| Interference | A phase that a second H turns into a chance |
| Entangled trio | The circuit the app opens with |
| Teleportation | A state moved with measurements and corrections |
| Superdense coding | Two classical bits sent with one qubit |
| Quantum Fourier transform | The transform used by phase estimation |
| Grover search | Finding one marked answer |
| Deutsch-Jozsa | Telling a constant function from a balanced one |
| Bernstein-Vazirani | Finding a hidden string in one query |
| VQE and QAOA circuits | Starting points for the two optimization screens |

## The Wizard guide

Click the wizard at the bottom left, or **Guide** on an example card. The guide explains the current gate, shows what it changed, and then measures the circuit and explains the counts. Use **Next**, **Back**, the arrow keys, or click a gate.

![The Wizard guide on the CNOT of a Bell pair](docs/screens/guide.png)

![The guide after measuring a Bell pair 1024 times](docs/screens/guide-result.png)

All 20 examples have their own text. For a circuit you build yourself, Gemini can write the guide once you add a free key under **QForge → Gemini key**. Only the gates and their simulated results are sent. A finished guide is kept on your computer. Without a key, the guide still explains each gate in general.

## Code

The **Code** tab shows the open circuit as Qiskit or PennyLane, and keeps that code up to date. Write or paste your own and press **Run**, or Cmd/Ctrl+Enter. The code runs with the Python on your computer, so loops and functions work.

![Teleportation written in Qiskit and drawn as a circuit](docs/screens/code.png)

Gates that depend on a measurement are drawn with a double line. To add one by hand, place a gate after a **Measure**, click it, and set **Run if**.

Larger gates arrive as one labelled block. Click a block to open or close it. Shor's algorithm below is 240 gates, shown as a few blocks.

![Shor's algorithm drawn as blocks](docs/screens/blocks.png)

Open parameters become sliders. Moving a slider updates the circuit and the chances.

![Open Qiskit parameters as sliders](docs/screens/sliders.png)

If Qiskit or PennyLane is missing, **Install** puts it in QForge's own folder. Code has the same access to your files as any Python program, so only run code you trust. It never runs by itself, and it stops after 60 seconds.

A circuit from code can have 2 to 20 qubits and up to 2000 gates. Qiskit writes results with q0 on the right. QForge writes q0 on the left.

## VQE

**VQE** looks for the lowest energy of a small Hamiltonian: XX + ZZ, the H2 molecule, transverse Ising, Heisenberg XXZ, or one you type. Choose an ansatz and an optimizer, then press **Run**. The curve falls toward the exact energy. **Open circuit** puts the best circuit in the editor.

![VQE after 40 steps, with the energy curve and the landscape](docs/screens/vqe.png)

## QAOA

**QAOA MaxCut** splits a graph into two groups so that as many edges as possible run between them. Pick a graph, the number of layers and an optimizer, then press **Run**. The graph shows the most likely split, and the list shows the other likely ones.

![QAOA on the 4-cycle after 40 steps](docs/screens/qaoa.png)

## Menu, profiles and About

Click the QForge logo at the top left to open, export, copy the circuit as QASM, save a preset, read the gate reference, add a Gemini key, or open About.

![The menu behind the QForge logo](docs/screens/menu.png)

**Log in** is optional. A profile stays on this computer and keeps its own settings and saved circuits. The password keeps profiles apart inside the app. The files are not encrypted, and there is no password reset.

![Creating a profile](docs/screens/login.png)

![About QForge](docs/screens/about.png)

## Limits

- The editor holds 2 to 20 qubits. A 20-qubit state is 16 MB, and the screen keeps a copy after each step.
- Code can draw up to 2000 gates.
- A measurement cannot depend on another measurement.
- Gate error is a simple random X, Y or Z mistake. It is not a model of one particular machine.
- QForge does not run circuits on a real quantum computer.
- Plots drawn by Python code are not shown.

## Build

You need CMake 3.20 or newer and a C++20 compiler. The libraries are already in `third_party/`.

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

On Debian or Ubuntu, install the window libraries first:

```bash
sudo apt install build-essential cmake git libgl1-mesa-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev libwayland-dev libxkbcommon-dev wayland-protocols zenity
```

## Run

- macOS: `open build/ui/QForge.app`
- Linux: `./build/ui/quantum-lab`
- Windows: `quantum-lab.exe` in `build/ui`

The Code tab needs Python 3 with Qiskit or PennyLane. If they are missing, the tab offers to install them.

## Conventions

| Topic | Convention |
| --- | --- |
| Start | Every qubit begins in \|0⟩ |
| Bit order | q0 is the top wire and the leftmost digit |
| Angles | Radians |
| Measurement | Shows chances. Collapse is off until you turn it on |

## Previous version

The earlier retro version of this project is in [`old work`](old%20work/). The current app is the one at the top of this repository.
