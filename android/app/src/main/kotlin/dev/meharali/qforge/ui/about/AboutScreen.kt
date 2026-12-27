package dev.meharali.qforge.ui.about

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalUriHandler
import androidx.compose.ui.unit.dp

@Composable
fun AboutScreen(
  themePreference: ThemePreference,
  modifier: Modifier = Modifier,
) {
  val uri = LocalUriHandler.current
  Column(
    modifier = modifier.fillMaxSize().padding(16.dp).verticalScroll(rememberScrollState()),
    verticalArrangement = Arrangement.spacedBy(12.dp),
  ) {
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(16.dp)) {
      EntangledRingsIcon()
      Column {
        Text("QForge", style = MaterialTheme.typography.headlineSmall)
        Text("State-vector quantum simulator", style = MaterialTheme.typography.bodyMedium)
      }
    }
    Text(
      "Quantum Circuit Lab — an educational state-vector simulator.\n\n" +
        "Built by Mehar Ali\n" +
        "CS @ Information Technology University (ITU)\n" +
        "Qiskit Fall Fest organizer | VQC research | QCIT on YouTube\n\n" +
        "Conventions: q0 is top wire (MSB). Initial state |0...0>.\n" +
        "Engine: C++20 state-vector simulator. Phone UI: Jetpack Compose.",
      style = MaterialTheme.typography.bodyLarge,
    )
    Text("Appearance", style = MaterialTheme.typography.titleMedium)
    ThemeToggle(themePreference, modifier = Modifier.fillMaxWidth())
    Text("Links", style = MaterialTheme.typography.titleMedium)
    TextButton(onClick = { uri.openUri("https://www.youtube.com/@QCIT") }) { Text("QCIT on YouTube") }
    TextButton(onClick = { uri.openUri("https://meharali.dev") }) { Text("Portfolio (meharali.dev)") }
  }
}
