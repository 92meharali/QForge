# QForge product plan

The first release should let a student build an experiment and explain the result without leaving the circuit editor. Keep the local C++ engine and the retro instrument feel. Make the editor, VQE and QAOA share a single route from circuit to evidence.

## 1. Interactive workbench (implemented locally)

- Establish the baseline with the original tests. Add checks for phase, entanglement, sampling, and the algorithm examples. Correct any discrepancies before building visualizations on them.
- Put the circuit, playback controls and live outputs on the same screen. Start with an editable example. Make starting blank, changing qubit count, editing angles, deleting and undoing obvious.
- Show amplitudes, phase, single-qubit Bloch vectors and entropy. Pin a reference, then compare fidelity after an edit. Compare exact probabilities against seeded samples and copy data to a spreadsheet.
- Sweep one gate angle at a time. Make it possible to pick a point, apply it to the circuit, inspect the outcome and undo the change.
- Provide a launchable Mac app, native dialogs, a verified screenshot, reproducible build instructions and regression tests.

Acceptance exercise: start with a Bell pair, pin it, add Z to one wire and observe unchanged probabilities but zero fidelity. Then sweep a rotation, apply its minimum and maximum and check both predictions by sampling.

## 2. Reproducible projects

- Introduce a versioned project alongside portable circuit JSON. Store preparation, measurement policy, seed, reference, sweep and optimizer configuration. Include migrations, autosave recovery and dirty-document prompts.
- Check OpenQASM against independent tools, including controlled-rotation aliases, multi-register input and classical feedback. Local round trips now cover all 20 examples.
- Add a headless runner that consumes the same project and writes JSON or CSV. Compare desktop and command-line results on a shared corpus in CI.

## 3. Experiments and teaching

- Add controlled noise experiments with independent trajectories, error bars and an explicit distinction between a trajectory and a mixed state. Validate simple channels analytically first.
- Add guided labs on interference, entanglement, search and variational optimization. Let learners predict a result and test it against the simulator.
- Compare multiple VQE and QAOA runs on a common chart with objective, initialization, seed and evaluation count recorded. Expand the weighted QAOA gradient regression to larger graph families.

## 4. Distribution

- Profile interaction latency and checkpoint memory on long circuits. Set budgets before increasing the interactive qubit limit.
- Verify keyboard navigation, high DPI, reduced window sizes, import and export on macOS, Windows and Linux. Ship signed releases once platform credentials and release approval are available.
