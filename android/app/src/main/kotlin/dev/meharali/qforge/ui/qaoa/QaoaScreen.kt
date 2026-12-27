package dev.meharali.qforge.ui.qaoa

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import dev.meharali.qforge.QForgeSession
import dev.meharali.qforge.ui.vqe.EnergyCurve
import dev.meharali.qforge.ui.vqe.jsonDoubles
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject

private val graphPresets =
  mapOf(
    "cycle-4" to (4 to listOf(0 to 1, 1 to 2, 2 to 3, 3 to 0)),
    "path-4" to (4 to listOf(0 to 1, 1 to 2, 2 to 3)),
    "triangle" to (3 to listOf(0 to 1, 1 to 2, 2 to 0)),
    "square+diag" to (4 to listOf(0 to 1, 1 to 2, 2 to 3, 3 to 0, 0 to 2)),
  )
private val optimizers = listOf("parameter-shift", "coordinate")

@Composable
fun QaoaScreen(session: QForgeSession, modifier: Modifier = Modifier) {
  val scope = rememberCoroutineScope()
  var preset by remember { mutableStateOf("cycle-4") }
  var qubits by remember { mutableIntStateOf(4) }
  var layers by remember { mutableIntStateOf(1) }
  var optimizer by remember { mutableStateOf("parameter-shift") }
  var stepSize by remember { mutableFloatStateOf(0.25f) }
  var maxIters by remember { mutableIntStateOf(12) }
  var edgeText by remember { mutableStateOf("0-1, 1-2, 2-3, 3-0") }
  var energies by remember { mutableStateOf(listOf<Double>()) }
  var summary by remember { mutableStateOf("Pick a MaxCut graph, then Run.") }
  var busy by remember { mutableStateOf(false) }
  var opened by remember { mutableStateOf(false) }

  fun applyPreset(name: String) {
    val (n, edges) = graphPresets.getValue(name)
    qubits = n
    edgeText = edges.joinToString(", ") { "${it.first}-${it.second}" }
    preset = name
  }

  fun configureJson(): String {
    val o = JSONObject()
    o.put("qubits", qubits)
    o.put("layers", layers)
    o.put("optimizer", optimizer)
    o.put("stepSize", stepSize.toDouble())
    val edges = JSONArray()
    parseEdges(edgeText).forEach { (a, b) ->
      edges.put(JSONArray().put(a).put(b))
    }
    o.put("edges", edges)
    return o.toString()
  }

  Column(
    modifier = modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp),
    verticalArrangement = Arrangement.spacedBy(12.dp),
  ) {
    Text("QAOA", style = MaterialTheme.typography.headlineMedium)
    Text(
      "MaxCut QAOA. Cost is ZZ on each edge; mixer is Rx. Optimization and the circuit live in the C++ session.",
      style = MaterialTheme.typography.bodyMedium,
    )
    Text("Graph", style = MaterialTheme.typography.titleSmall)
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      graphPresets.keys.forEach { name ->
        FilterChip(
          selected = preset == name,
          onClick = { applyPreset(name) },
          label = { Text(name) },
        )
      }
    }
    OutlinedTextField(
      value = edgeText,
      onValueChange = {
        edgeText = it
        preset = "custom"
      },
      modifier = Modifier.fillMaxWidth(),
      label = { Text("Edges (u-v, …)") },
    )
    Text("Qubits: $qubits")
    Slider(
      value = qubits.toFloat(),
      onValueChange = { qubits = it.toInt().coerceIn(2, 8) },
      valueRange = 2f..8f,
      steps = 5,
    )
    Text("p layers: $layers")
    Slider(
      value = layers.toFloat(),
      onValueChange = { layers = it.toInt().coerceIn(1, 6) },
      valueRange = 1f..6f,
      steps = 4,
    )
    Text("Optimizer", style = MaterialTheme.typography.titleSmall)
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      optimizers.forEach { name ->
        FilterChip(
          selected = optimizer == name,
          onClick = { optimizer = name },
          label = { Text(name) },
        )
      }
    }
    Text("Step size: ${"%.2f".format(stepSize)}")
    Slider(value = stepSize, onValueChange = { stepSize = it }, valueRange = 0.05f..0.8f)
    Text("Iterations: $maxIters")
    Slider(
      value = maxIters.toFloat(),
      onValueChange = { maxIters = it.toInt().coerceIn(4, 40) },
      valueRange = 4f..40f,
    )
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      Button(
        enabled = !busy,
        onClick = {
          busy = true
          opened = false
          scope.launch {
            val json =
              withContext(Dispatchers.Default) {
                session.qaoaConfigure(configureJson())
                session.qaoaRun(maxIters)
              }
            val o = JSONObject(json)
            energies = jsonDoubles(o.optJSONArray("energies"))
            val params = jsonDoubles(o.optJSONArray("bestParams"))
            summary =
              buildString {
                append(o.optString("message", "QAOA MaxCut"))
                append("  E=").append("%.6f".format(o.optDouble("energy")))
                append("  p=").append(o.optInt("layers"))
                append("  ").append(o.optString("optimizer"))
                if (params.isNotEmpty()) {
                  append("\nγ,β = ")
                  append(params.joinToString { "%.3f".format(it) })
                }
              }
            busy = false
          }
        },
      ) {
        Text(if (busy) "Running…" else "Run QAOA")
      }
      OutlinedButton(
        enabled = !busy,
        onClick = {
          session.qaoaOpenCircuit()
          opened = true
        },
      ) {
        Text("Open circuit")
      }
    }
    if (opened) {
      Text("QAOA circuit loaded into the session.", style = MaterialTheme.typography.bodySmall)
    }
    Text(summary, style = MaterialTheme.typography.bodyMedium)
    if (energies.isNotEmpty()) {
      Text("Energy curve", style = MaterialTheme.typography.titleSmall)
      EnergyCurve(energies = energies, modifier = Modifier.fillMaxWidth())
    }
  }
}

private fun parseEdges(text: String): List<Pair<Int, Int>> {
  return text
    .split(',', ';', '\n')
    .map { it.trim() }
    .filter { it.isNotEmpty() }
    .mapNotNull { token ->
      val parts = token.split('-', '–', ':').map { it.trim() }.filter { it.isNotEmpty() }
      if (parts.size < 2) return@mapNotNull null
      val a = parts[0].toIntOrNull() ?: return@mapNotNull null
      val b = parts[1].toIntOrNull() ?: return@mapNotNull null
      a to b
    }
}
