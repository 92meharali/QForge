package dev.meharali.qforge.ui.circuit

import org.json.JSONArray
import org.json.JSONObject

data class GateInfo(
  val kind: String,
  val name: String,
  val tooltip: String,
  val numQubits: Int,
  val parametric: Boolean,
)

data class CircuitOp(
  val id: Int,
  val kind: String,
  val name: String,
  val column: Int,
  val qubit: Int,
  val qubit2: Int,
  val qubit3: Int,
  val param1: Double,
  val param2: Double,
  val param3: Double,
  val numQubits: Int,
  val parametric: Boolean,
)

data class Amplitude(
  val index: Int,
  val label: String,
  val re: Double,
  val im: Double,
  val probability: Double,
  val phase: Double,
)

data class QubitBloch(
  val probZero: Double,
  val probOne: Double,
  val blochX: Double,
  val blochY: Double,
  val blochZ: Double,
)

data class ShotBin(val index: Int, val label: String, val count: Int)

data class SweepPoint(val angle: Double, val probabilities: List<Amplitude>)

data class ExampleItem(val name: String, val category: String, val description: String, val assetPath: String?)

fun parseGateCatalog(json: String): List<GateInfo> {
  val arr = JSONArray(json)
  return buildList {
    for (i in 0 until arr.length()) {
      val o = arr.getJSONObject(i)
      add(
        GateInfo(
          kind = o.getString("kind"),
          name = o.optString("name"),
          tooltip = o.optString("tooltip"),
          numQubits = o.optInt("numQubits", 1),
          parametric = o.optBoolean("parametric"),
        )
      )
    }
  }
}

fun parseCircuitOps(json: String): Triple<Int, String, List<CircuitOp>> {
  val o = JSONObject(json)
  val n = o.optInt("num_qubits", 2)
  val desc = o.optString("description")
  val ops = mutableListOf<CircuitOp>()
  val detailed = o.optJSONArray("operationsDetailed")
  if (detailed != null) {
    for (i in 0 until detailed.length()) {
      val g = detailed.getJSONObject(i)
      ops += CircuitOp(
        id = g.optInt("id"),
        kind = g.optString("kind"),
        name = g.optString("name"),
        column = g.optInt("column"),
        qubit = g.optInt("qubit"),
        qubit2 = g.optInt("qubit2", -1),
        qubit3 = g.optInt("qubit3", -1),
        param1 = g.optDouble("param1"),
        param2 = g.optDouble("param2"),
        param3 = g.optDouble("param3"),
        numQubits = g.optInt("numQubits", 1),
        parametric = g.optBoolean("parametric"),
      )
    }
  }
  return Triple(n, desc, ops)
}

data class SimState(
  val currentStep: Int,
  val totalSteps: Int,
  val highlightColumn: Int,
  val amplitudes: List<Amplitude>,
)

fun parseSimState(json: String): SimState {
  val o = JSONObject(json)
  val arr = o.optJSONArray("amplitudes") ?: JSONArray()
  val amps = buildList {
    for (i in 0 until arr.length()) {
      val a = arr.getJSONObject(i)
      add(
        Amplitude(
          index = a.optInt("index"),
          label = a.optString("label"),
          re = a.optDouble("re"),
          im = a.optDouble("im"),
          probability = a.optDouble("probability"),
          phase = a.optDouble("phase"),
        )
      )
    }
  }
  return SimState(
    currentStep = o.optInt("currentStep"),
    totalSteps = o.optInt("totalSteps"),
    highlightColumn = o.optInt("highlightColumn", -1),
    amplitudes = amps,
  )
}

fun parseQubitViews(json: String): List<QubitBloch> {
  val arr = JSONArray(json)
  return buildList {
    for (i in 0 until arr.length()) {
      val o = arr.getJSONObject(i)
      add(
        QubitBloch(
          probZero = o.optDouble("probZero"),
          probOne = o.optDouble("probOne"),
          blochX = o.optDouble("blochX"),
          blochY = o.optDouble("blochY"),
          blochZ = o.optDouble("blochZ"),
        )
      )
    }
  }
}

fun parseShots(json: String): List<ShotBin> {
  val arr = JSONArray(json)
  return buildList {
    for (i in 0 until arr.length()) {
      val o = arr.getJSONObject(i)
      add(ShotBin(o.optInt("index"), o.optString("label"), o.optInt("count")))
    }
  }
}

fun parseSweep(json: String): List<SweepPoint> {
  val arr = JSONArray(json)
  return buildList {
    for (i in 0 until arr.length()) {
      val o = arr.getJSONObject(i)
      val probs = o.optJSONArray("probabilities") ?: JSONArray()
      val amps = buildList {
        for (j in 0 until probs.length()) {
          val p = probs.getJSONObject(j)
          add(
            Amplitude(
              index = p.optInt("index"),
              label = p.optString("label"),
              re = 0.0,
              im = 0.0,
              probability = p.optDouble("probability"),
              phase = 0.0,
            )
          )
        }
      }
      add(SweepPoint(o.optDouble("angle"), amps))
    }
  }
}

fun parsePresetMeta(json: String, assetPath: String): ExampleItem {
  val o = JSONObject(json)
  val name = assetPath.substringAfterLast('/').removeSuffix(".json").replace('_', ' ')
  return ExampleItem(
    name = name.replaceFirstChar { it.uppercase() },
    category = o.optString("category", "Uncategorized"),
    description = o.optString("description"),
    assetPath = assetPath,
  )
}
