package dev.meharali.qforge.ui.wizard

import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import dev.meharali.qforge.QForgeSession
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext

@Composable
fun WizardScreen(
  session: QForgeSession,
  presetId: String? = null,
  onHighlightColumn: (Int) -> Unit = {},
  modifier: Modifier = Modifier,
) {
  val context = LocalContext.current
  val keyStore = remember { GeminiKeyStore(context) }
  val circuitJson = remember(session, session.gateCount(), session.numQubits) { session.circuitJson() }
  val catalogJson = remember(session) { session.gatesCatalogJson() }
  val bundled = presetId?.let { BundledWizardGuides.forPreset(it) }
  val steps =
    remember(circuitJson, catalogJson, bundled) {
      if (bundled != null && bundled.steps.isNotEmpty()) bundled.steps
      else GateExplainer.stepsFromCircuit(circuitJson, catalogJson)
    }
  var index by remember(steps) { mutableIntStateOf(0) }
  val step = steps.getOrNull(index)
  var geminiKey by remember { mutableStateOf(keyStore.getKey()) }
  var geminiText by remember { mutableStateOf("") }
  var geminiBusy by remember { mutableStateOf(false) }
  var geminiError by remember { mutableStateOf<String?>(null) }
  val scope = rememberCoroutineScope()

  LaunchedEffect(step?.column) { onHighlightColumn(step?.column ?: -1) }

  Column(
    modifier = modifier.fillMaxSize().padding(16.dp).verticalScroll(rememberScrollState()),
    verticalArrangement = Arrangement.spacedBy(12.dp),
  ) {
    Text(bundled?.title ?: "Wizard", style = MaterialTheme.typography.headlineSmall)
    bundled?.intro?.takeIf { it.isNotBlank() }?.let { intro ->
      Text(intro, style = MaterialTheme.typography.bodyMedium)
    }
    if (steps.isNotEmpty()) {
      LinearProgressIndicator(
        progress = { (index + 1).toFloat() / steps.size.toFloat() },
        modifier = Modifier.fillMaxWidth(),
      )
      Text("Step ${index + 1} of ${steps.size}", style = MaterialTheme.typography.labelMedium)
    }
    if (step != null) {
      Text(step.title, style = MaterialTheme.typography.titleMedium)
      Text(step.body, style = MaterialTheme.typography.bodyLarge)
    } else {
      Text("No gates to walk. Load a circuit or a preset first.")
    }
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      OutlinedButton(onClick = { if (index > 0) index -= 1 }, enabled = index > 0) { Text("Back") }
      Button(onClick = { if (index < steps.lastIndex) index += 1 }, enabled = index < steps.lastIndex) {
        Text("Next")
      }
    }
    Text("Optional Gemini guide", style = MaterialTheme.typography.titleSmall)
    OutlinedTextField(
      value = geminiKey,
      onValueChange = {
        geminiKey = it
        keyStore.setKey(it)
      },
      modifier = Modifier.fillMaxWidth(),
      label = { Text("Gemini API key (app-private)") },
      singleLine = true,
    )
    OutlinedButton(
      onClick = {
        geminiBusy = true
        geminiError = null
        scope.launch {
          try {
            val text =
              withContext(Dispatchers.IO) {
                GeminiGuide.explain(geminiKey, circuitJson, step?.title.orEmpty(), step?.body.orEmpty())
              }
            geminiText = text
          } catch (ex: Exception) {
            geminiError = ex.message
          } finally {
            geminiBusy = false
          }
        }
      },
      enabled = !geminiBusy && geminiKey.isNotBlank() && step != null,
    ) {
      Text(if (geminiBusy) "Asking Gemini…" else "Ask Gemini about this step")
    }
    geminiError?.let { Text(it, color = MaterialTheme.colorScheme.error) }
    if (geminiText.isNotBlank()) {
      Text(geminiText, style = MaterialTheme.typography.bodyMedium)
    }
  }
}
