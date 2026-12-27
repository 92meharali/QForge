package dev.meharali.qforge.ui.wizard

import org.json.JSONArray
import org.json.JSONObject

/**
 * Fallback walk text when a preset has no bundled Wizard copy.
 * This checkout has no `ui/explain.cpp`; we use quantum-core `gate_info` via
 * [dev.meharali.qforge.QForgeSession.gatesCatalogJson] (same tooltips, no ImGui).
 */
object GateExplainer {
  fun stepsFromCircuit(circuitJson: String, catalogJson: String): List<WizardStep> {
    val circuit = JSONObject(circuitJson)
    val ops = circuit.optJSONArray("operationsDetailed") ?: circuit.optJSONArray("operations")
      ?: JSONArray()
    val catalog = catalogByKind(catalogJson)
    val steps = mutableListOf<WizardStep>()
    steps +=
      WizardStep(
        title = "Initial state",
        body =
          circuit.optString("description").ifBlank {
            "The register starts in |${"0".repeat(circuit.optInt("num_qubits", 2))}⟩ (q0 is the top wire, MSB)."
          },
        column = -1,
      )
    for (i in 0 until ops.length()) {
      val op = ops.getJSONObject(i)
      val kind = op.optString("kind").ifBlank { op.optString("gate") }
      val info = catalog[kind] ?: catalog[kind.uppercase()]
      val title = info?.optString("name").orEmpty().ifBlank { kind }
      val tooltip = info?.optString("tooltip").orEmpty()
      val q = op.optInt("qubit")
      val q2 = op.optInt("qubit2", -1)
      val q3 = op.optInt("qubit3", -1)
      val wires =
        buildString {
          append("q$q")
          if (q2 >= 0) append(", q$q2")
          if (q3 >= 0) append(", q$q3")
        }
      val params =
        listOf("param1", "param2", "param3")
          .map { op.optDouble(it, 0.0) }
          .filter { it != 0.0 }
      val paramText =
        if (params.isEmpty()) ""
        else " Angle(s): ${params.joinToString { "%.4f".format(it) }} rad."
      steps +=
        WizardStep(
          title = "Step ${i + 1}: $title on $wires",
          body = (tooltip.ifBlank { "Apply $kind." } + paramText).trim(),
          column = op.optInt("column", i),
          kind = kind,
        )
    }
    return steps
  }

  private fun catalogByKind(catalogJson: String): Map<String, JSONObject> {
    val arr = JSONArray(catalogJson)
    val map = mutableMapOf<String, JSONObject>()
    for (i in 0 until arr.length()) {
      val o = arr.getJSONObject(i)
      map[o.optString("kind")] = o
      map[o.optString("name")] = o
    }
    return map
  }
}
