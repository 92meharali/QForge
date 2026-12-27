package dev.meharali.qforge.ui.vqe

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
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject

private val hamiltonians = listOf("h2", "ising", "heisenberg", "custom")
private val optimizers = listOf("parameter-shift", "coordinate")

@Composable
fun VqeScreen(session: QForgeSession, modifier: Modifier = Modifier) {
  val scope = rememberCoroutineScope()
  var hamiltonian by remember { mutableStateOf("h2") }
  var qubits by remember { mutableIntStateOf(2) }
  var layers by remember { mutableIntStateOf(2) }
  var optimizer by remember { mutableStateOf("parameter-shift") }
  var stepSize by remember { mutableFloatStateOf(0.25f) }
  var maxIters by remember { mutableIntStateOf(12) }
  var energies by remember { mutableStateOf(listOf<Double>()) }
  var summary by remember { mutableStateOf("Configure a Hamiltonian, then Run.") }
  var terms by remember { mutableStateOf("") }
  var customTerms by remember { mutableStateOf("ZI 0.5, IZ 0.5, ZZ 0.25") }
  var busy by remember { mutableStateOf(false) }
  var opened by remember { mutableStateOf(false) }

  fun configureJson(): String {
    val o = JSONObject()
    if (hamiltonian == "custom") {
      val ham = JSONObject()
      val arr = JSONArray()
      parseCustomTerms(customTerms).forEach { (pauli, coeff) ->
        arr.put(JSONObject().put("pauli", pauli).put("coeff", coeff))
      }
      ham.put("terms", arr)
      o.put("hamiltonian", ham)
    } else {
      o.put("hamiltonian", hamiltonian)
    }
    o.put("layers", layers)
    o.put("optimizer", optimizer)
    o.put("stepSize", stepSize.toDouble())
    o.put("qubits", qubits)
    return o.toString()
  }

  Column(
    modifier = modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp),
    verticalArrangement = Arrangement.spacedBy(12.dp),
  ) {
    Text("VQE", style = MaterialTheme.typography.headlineMedium)
    Text(
      "Hardware-efficient Ry + CNOT ansatz. Energy is evaluated by the C++ session on the on-device simulator.",
      style = MaterialTheme.typography.bodyMedium,
    )
    Text("Hamiltonian", style = MaterialTheme.typography.titleSmall)
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      hamiltonians.forEach { name ->
        FilterChip(
          selected = hamiltonian == name,
          onClick = { hamiltonian = name },
          label = { Text(name) },
        )
      }
    }
    if (hamiltonian != "h2") {
      Text("Qubits: $qubits")
      Slider(
        value = qubits.toFloat(),
        onValueChange = { qubits = it.toInt().coerceIn(2, 8) },
        valueRange = 2f..8f,
        steps = 5,
      )
    }
    if (hamiltonian == "custom") {
      OutlinedTextField(
        value = customTerms,
        onValueChange = { customTerms = it },
        modifier = Modifier.fillMaxWidth(),
        label = { Text("Pauli terms (ZI 0.5, IZ 0.5, …)") },
      )
    }
    Text("Ansatz layers: $layers")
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
    Slider(
      value = stepSize,
      onValueChange = { stepSize = it },
      valueRange = 0.05f..0.8f,
    )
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
            val parsed =
              withContext(Dispatchers.Default) {
                session.vqeConfigure(configureJson())
                parseOptResult(session.vqeRun(maxIters))
              }
            energies = parsed.energies
            summary = parsed.summary
            terms = parsed.terms
            busy = false
          }
        },
      ) {
        Text(if (busy) "Running…" else "Run VQE")
      }
      OutlinedButton(
        enabled = !busy,
        onClick = {
          session.vqeOpenCircuit()
          opened = true
        },
      ) {
        Text("Open circuit")
      }
    }
    if (opened) {
      Text("Ansatz loaded into the session circuit.", style = MaterialTheme.typography.bodySmall)
    }
    Text(summary, style = MaterialTheme.typography.bodyMedium)
    if (energies.isNotEmpty()) {
      Text("Energy curve", style = MaterialTheme.typography.titleSmall)
      EnergyCurve(energies = energies, modifier = Modifier.fillMaxWidth())
    }
    if (terms.isNotEmpty()) {
      Text("Pauli terms", style = MaterialTheme.typography.titleSmall)
      Text(terms, style = MaterialTheme.typography.bodySmall)
    }
  }
}

internal data class OptPlot(val energies: List<Double>, val summary: String, val terms: String)

internal fun parseOptResult(json: String): OptPlot {
  val o = JSONObject(json)
  val energies = jsonDoubles(o.optJSONArray("energies"))
  val params = jsonDoubles(o.optJSONArray("bestParams"))
  val termRows = o.optJSONArray("terms")
  val termText =
    buildString {
      if (termRows != null) {
        for (i in 0 until termRows.length()) {
          val t = termRows.getJSONObject(i)
          append(t.optString("pauli"))
          append("  ")
          append("%.4f".format(t.optDouble("coeff")))
          append('\n')
        }
      }
    }
  val summary =
    buildString {
      append(o.optString("message", "VQE"))
      append("  E=").append("%.6f".format(o.optDouble("energy")))
      append("  layers=").append(o.optInt("layers"))
      append("  ").append(o.optString("optimizer"))
      if (params.isNotEmpty()) {
        append("\nparams=")
        append(params.joinToString { "%.3f".format(it) })
      }
    }
  return OptPlot(energies, summary, termText)
}

internal fun jsonDoubles(arr: JSONArray?): List<Double> {
  if (arr == null) return emptyList()
  return List(arr.length()) { arr.getDouble(it) }
}

private fun parseCustomTerms(text: String): List<Pair<String, Double>> {
  return text
    .split(',', ';', '\n')
    .map { it.trim() }
    .filter { it.isNotEmpty() }
    .mapNotNull { token ->
      val parts = token.split(Regex("\\s+|=")).map { it.trim() }.filter { it.isNotEmpty() }
      if (parts.isEmpty()) return@mapNotNull null
      val pauli = parts[0].uppercase()
      val coeff = parts.getOrNull(1)?.toDoubleOrNull() ?: 1.0
      pauli to coeff
    }
}
