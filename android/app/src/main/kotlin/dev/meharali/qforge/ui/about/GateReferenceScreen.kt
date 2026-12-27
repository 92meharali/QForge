package dev.meharali.qforge.ui.about

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import org.json.JSONArray
import org.json.JSONObject

data class GateRef(
  val kind: String,
  val name: String,
  val tooltip: String,
  val numQubits: Int,
  val parametric: Boolean,
)

fun parseGateCatalog(catalogJson: String): List<GateRef> {
  val arr = JSONArray(catalogJson)
  val out = mutableListOf<GateRef>()
  for (i in 0 until arr.length()) {
    val o: JSONObject = arr.getJSONObject(i)
    out +=
      GateRef(
        kind = o.optString("kind"),
        name = o.optString("name"),
        tooltip = o.optString("tooltip"),
        numQubits = o.optInt("numQubits", 1),
        parametric = o.optBoolean("parametric"),
      )
  }
  return out
}

@Composable
fun GateReferenceScreen(
  catalogJson: String,
  modifier: Modifier = Modifier,
) {
  val gates = remember(catalogJson) { parseGateCatalog(catalogJson) }
  var query by remember { mutableStateOf("") }
  val filtered =
    remember(gates, query) {
      val q = query.trim().lowercase()
      if (q.isEmpty()) gates
      else gates.filter { it.kind.lowercase().contains(q) || it.name.lowercase().contains(q) || it.tooltip.lowercase().contains(q) }
    }
  Column(modifier.fillMaxSize().padding(16.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
    Text("Gate reference", style = MaterialTheme.typography.headlineSmall)
    Text("Tooltips from quantum-core gate_info (same catalog as the Wizard fallback).", style = MaterialTheme.typography.bodyMedium)
    OutlinedTextField(
      value = query,
      onValueChange = { query = it },
      modifier = Modifier.fillMaxWidth(),
      label = { Text("Search") },
      singleLine = true,
    )
    LazyColumn(verticalArrangement = Arrangement.spacedBy(12.dp)) {
      items(filtered, key = { it.kind }) { gate ->
        Column {
          Text("${gate.kind}  ·  ${gate.name}", style = MaterialTheme.typography.titleSmall)
          val extra =
            buildString {
              append(if (gate.numQubits == 1) "1 qubit" else "${gate.numQubits} qubits")
              if (gate.parametric) append(" · parametric")
            }
          Text(extra, style = MaterialTheme.typography.labelMedium)
          Text(gate.tooltip, style = MaterialTheme.typography.bodyMedium)
        }
      }
    }
  }
}
