package dev.meharali.qforge.ui.wizard

data class WizardStep(
  val title: String,
  val body: String,
  val column: Int = -1,
  val kind: String = "",
)

data class WizardGuide(
  val id: String,
  val title: String,
  val intro: String,
  val steps: List<WizardStep>,
)

object BundledWizardGuides {
  fun forPreset(id: String): WizardGuide? = guides[id]

  private val guides: Map<String, WizardGuide> =
    listOf(
      WizardGuide(
        id = "bell_phi_plus",
        title = "Bell state |Φ+⟩",
        intro = "Two qubits start in |00⟩. Hadamard then CNOT make the entangled Bell pair (|00⟩+|11⟩)/√2.",
        steps =
          listOf(
            WizardStep("Start", "Both wires are |0⟩. q0 is the top wire (MSB).", -1),
            WizardStep("H on q0", "Hadamard puts q0 into (|0⟩+|1⟩)/√2. The pair is (|00⟩+|10⟩)/√2.", 0, "H"),
            WizardStep("CNOT", "CNOT from q0 to q1 copies the superposition onto q1: (|00⟩+|11⟩)/√2.", 1, "CX"),
          ),
      ),
      WizardGuide(
        id = "superposition",
        title = "Single-qubit superposition",
        intro = "A Hadamard on q0 alone yields (|00⟩+|10⟩)/√2 (q0 is MSB).",
        steps =
          listOf(
            WizardStep("Start", "Register is |00⟩.", -1),
            WizardStep("H on q0", "Equal superposition on the top wire.", 0, "H"),
          ),
      ),
      WizardGuide(
        id = "entangle_y",
        title = "Entangle + Y",
        intro = "Bell pair, then a Y rotation on q1.",
        steps =
          listOf(
            WizardStep("H on q0", "Superposition on the control.", 0, "H"),
            WizardStep("CNOT", "Entangle q1 with q0.", 1, "CX"),
            WizardStep("Y on q1", "Pauli-Y on the target mixes bit and phase.", 2, "Y"),
          ),
      ),
      WizardGuide(
        id = "ghz_3",
        title = "3-qubit GHZ",
        intro = "(|000⟩+|111⟩)/√2 — all qubits agree.",
        steps =
          listOf(
            WizardStep("H on q0", "Superposition of |000⟩ and |100⟩.", 0, "H"),
            WizardStep("CNOT 0→1", "q1 matches q0.", 1, "CX"),
            WizardStep("CNOT 0→2", "q2 matches q0: GHZ.", 2, "CX"),
          ),
      ),
      WizardGuide(
        id = "phase_kick",
        title = "Phase kickback",
        intro = "H–CZ–H on a control tests a relative phase.",
        steps =
          listOf(
            WizardStep("H on q0", "Control in superposition.", 0, "H"),
            WizardStep("CZ", "Phase of −1 when both qubits are |1⟩.", 1, "CZ"),
            WizardStep("H on q0", "Interference maps the phase onto the computational basis.", 2, "H"),
          ),
      ),
      WizardGuide(
        id = "swap_test",
        title = "SWAP test (demo)",
        intro = "X then SWAP moves an excitation from q0 to q1.",
        steps =
          listOf(
            WizardStep("X on q0", "Flip the top wire to |1⟩.", 0, "X"),
            WizardStep("SWAP", "Exchange the two wires.", 1, "SW"),
          ),
      ),
      WizardGuide(
        id = "teleportation",
        title = "Teleportation (demo)",
        intro = "Share entanglement, then Bell-analyze Alice's qubit and correct Bob's.",
        steps =
          listOf(
            WizardStep("H on q1", "Start a Bell pair on q1–q2.", 0, "H"),
            WizardStep("CNOT 1→2", "Entangle the channel.", 1, "CX"),
            WizardStep("CNOT 0→1", "Alice entangles her data qubit with her half of the pair.", 2, "CX"),
            WizardStep("H on q0", "Complete Alice's Bell analysis.", 3, "H"),
            WizardStep("CZ", "Phase correction toward Bob.", 4, "CZ"),
            WizardStep("CNOT 0→2", "Bit correction onto Bob's qubit.", 5, "CX"),
          ),
      ),
      WizardGuide(
        id = "bernstein_vazirani",
        title = "Bernstein–Vazirani (s=10)",
        intro = "Phase kickback from a hidden string. After the final Hadamards, the input register reads s.",
        steps =
          listOf(
            WizardStep("Prepare", "Put inputs in superposition; ancilla in |−⟩ so the oracle writes phase.", -1),
            WizardStep("Oracle / H", "Each oracle CNOT or Z encodes one bit of s into phases.", 0),
          ),
      ),
      WizardGuide(
        id = "deutsch_jozsa",
        title = "Deutsch–Jozsa (constant)",
        intro = "Constant f=0 (identity oracle). After the Hadamard sandwich the inputs return to |00⟩.",
        steps =
          listOf(
            WizardStep("Hadamards", "Superpose the input register and prepare the ancilla.", -1),
            WizardStep("Oracle", "Identity — no phase kickback.", 0),
            WizardStep("Final H", "Interference leaves |00⟩ on the inputs.", 1),
          ),
      ),
      WizardGuide(
        id = "grover_2",
        title = "2-qubit Grover (|11⟩)",
        intro = "One oracle (CZ) plus diffusion amplifies |11⟩.",
        steps =
          listOf(
            WizardStep("H on both", "Uniform superposition over 4 basis states.", 0, "H"),
            WizardStep("Oracle", "CZ marks |11⟩ with a minus sign.", 1, "CZ"),
            WizardStep("Diffusion", "Invert about the mean; |11⟩ grows.", 2),
          ),
      ),
      WizardGuide(
        id = "qft_3",
        title = "3-qubit QFT",
        intro = "H, controlled phase rotations, then SWAP to textbook bit order.",
        steps =
          listOf(
            WizardStep("H", "Each Hadamard starts a frequency bin.", 0, "H"),
            WizardStep("CRz", "Controlled phases encode binary fractions.", 1, "CRz"),
            WizardStep("SWAP", "Reverse wires to match the usual QFT output order.", 2, "SW"),
          ),
      ),
      WizardGuide(
        id = "superdense_coding",
        title = "Superdense coding",
        intro = "Share a Bell pair. Alice encodes two classical bits; Bob decodes with CNOT+H.",
        steps =
          listOf(
            WizardStep("Bell pair", "H then CNOT share entanglement.", 0),
            WizardStep("Encode", "X and/or Z on Alice's qubit pick the Bell label.", 1),
            WizardStep("Decode", "Bob's CNOT+H reads the two bits.", 2),
          ),
      ),
      WizardGuide(
        id = "vqc_demo",
        title = "Variational demo",
        intro = "Ry rotations plus a CNOT entangler. Sweep the Ry angles on the Circuit screen.",
        steps =
          listOf(
            WizardStep("Ry", "Parameterized Y rotations prepare a trial state.", 0, "Ry"),
            WizardStep("CNOT", "Entangle the two qubits.", 1, "CX"),
            WizardStep("Ry", "More rotation parameters after the entangler.", 2, "Ry"),
          ),
      ),
    )
      .associateBy { it.id }
}
