package dev.meharali.qforge.ui.code

import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.unit.dp
import com.chaquo.python.Python
import dev.meharali.qforge.QForgeSession
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

enum class CodeDialect {
  Qiskit,
  PennyLane,
}

@Composable
fun CodeScreen(session: QForgeSession, modifier: Modifier = Modifier) {
  val context = LocalContext.current
  val scope = rememberCoroutineScope()
  var dialect by remember { mutableStateOf(CodeDialect.Qiskit) }
  var source by remember { mutableStateOf(session.exportQiskit()) }
  var output by remember { mutableStateOf("") }
  var busy by remember { mutableStateOf(false) }

  fun loadFromCircuit() {
    source =
      when (dialect) {
        CodeDialect.Qiskit -> session.exportQiskit()
        CodeDialect.PennyLane -> session.exportPennyLane()
      }
    output = ""
  }

  Column(
    modifier = modifier.fillMaxSize().verticalScroll(rememberScrollState()).padding(16.dp),
    verticalArrangement = Arrangement.spacedBy(12.dp),
  ) {
    Text("Code", style = MaterialTheme.typography.headlineMedium)
    Text(
      "Edit the open circuit as Qiskit or PennyLane. Run uses Chaquopy plus a QForge stand-in — not desktop Aer or IBM Runtime.",
      style = MaterialTheme.typography.bodyMedium,
    )
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      FilterChip(
        selected = dialect == CodeDialect.Qiskit,
        onClick = {
          dialect = CodeDialect.Qiskit
          source = session.exportQiskit()
        },
        label = { Text("Qiskit") },
      )
      FilterChip(
        selected = dialect == CodeDialect.PennyLane,
        onClick = {
          dialect = CodeDialect.PennyLane
          source = session.exportPennyLane()
        },
        label = { Text("PennyLane") },
      )
    }
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      TextButton(onClick = { loadFromCircuit() }) { Text("Load from circuit") }
      Button(
        enabled = !busy,
        onClick = {
          busy = true
          output = "Running…"
          scope.launch {
            output =
              withContext(Dispatchers.Default) {
                runUserCode(context, session, source, dialect)
              }
            busy = false
          }
        },
      ) {
        Text(if (busy) "Running…" else "Run")
      }
    }
    OutlinedTextField(
      value = source,
      onValueChange = { source = it },
      modifier = Modifier.fillMaxWidth().heightIn(min = 220.dp),
      textStyle = MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace),
      label = { Text("Program") },
    )
    Text("Output", style = MaterialTheme.typography.titleMedium)
    Text(
      output.ifEmpty { "Run to apply the program to the on-device simulator." },
      modifier = Modifier.fillMaxWidth().horizontalScroll(rememberScrollState()),
      style = MaterialTheme.typography.bodySmall.copy(fontFamily = FontFamily.Monospace),
    )
  }
}

private fun runUserCode(
  context: android.content.Context,
  session: QForgeSession,
  source: String,
  dialect: CodeDialect,
): String {
  return try {
    PythonRuntime.ensureStarted(context)
    val py = Python.getInstance()
    val runner = py.getModule("qforge_runner")
    val dialectId = if (dialect == CodeDialect.Qiskit) "qiskit" else "pennylane"
    val raw = runner.callAttr("run", source, dialectId, session).toString()
    formatRunResult(raw)
  } catch (ex: Exception) {
    ex.message ?: ex.toString()
  }
}

private fun formatRunResult(raw: String): String {
  return try {
    val obj = JSONObject(raw)
    if (!obj.optBoolean("ok", false)) {
      buildString {
        if (obj.has("stdout") && obj.getString("stdout").isNotBlank()) {
          append(obj.getString("stdout"))
          append("\n")
        }
        append(obj.optString("error", raw))
      }
    } else {
      buildString {
        if (obj.has("stdout") && obj.getString("stdout").isNotBlank()) {
          append(obj.getString("stdout"))
          append("\n")
        }
        append(prettyState(obj.optString("state", "")))
      }
    }
  } catch (_: Exception) {
    raw
  }
}

private fun prettyState(stateJson: String): String {
  if (stateJson.isBlank()) return "(no state)"
  return try {
    val obj = JSONObject(stateJson)
    val amps = obj.optJSONArray("amplitudes") ?: return stateJson
    buildString {
      append("qubits=").append(obj.optInt("numQubits")).append('\n')
      for (i in 0 until amps.length()) {
        val a = amps.getJSONObject(i)
        val p = a.optDouble("probability", 0.0)
        if (p < 1e-6) continue
        append(a.optString("label"))
        append("  p=").append("%.4f".format(p))
        append("  phase=").append("%.3f".format(a.optDouble("phase", 0.0)))
        append('\n')
      }
    }
  } catch (_: Exception) {
    stateJson
  }
}
