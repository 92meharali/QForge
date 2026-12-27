package dev.meharali.qforge.ui.circuit

import android.app.Application
import android.content.ClipData
import android.content.ClipboardManager
import android.content.Context
import android.net.Uri
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.getValue
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import androidx.lifecycle.viewmodel.compose.viewModel
import dev.meharali.qforge.QForgeSession
import java.io.File

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun CircuitScreen(
  session: QForgeSession,
  modifier: Modifier = Modifier,
  onPresetLoaded: (String) -> Unit = {},
) {
  val app = LocalContext.current.applicationContext as Application
  val vm: CircuitViewModel = viewModel(factory = CircuitViewModel.Factory(app, session))
  val clipboard = app.getSystemService(Context.CLIPBOARD_SERVICE) as ClipboardManager
  var showExamples by remember { mutableStateOf(false) }
  var showSetup by remember { mutableStateOf(false) }
  var showSweep by remember { mutableStateOf(false) }
  var saveName by remember { mutableStateOf("") }
  var showSave by remember { mutableStateOf(false) }

  val importJson = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
    uri?.let { vm.importText(readUri(app, it), qasm = false) }
  }
  val importQasm = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
    uri?.let { vm.importText(readUri(app, it), qasm = true) }
  }
  val exportJson = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/json")) { uri ->
    uri?.let { writeUri(app, it, vm.exportJsonText()) }
  }
  val exportQasm = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("text/plain")) { uri ->
    uri?.let { writeUri(app, it, vm.exportQasmText()) }
  }

  Column(
    modifier
      .fillMaxSize()
      .verticalScroll(rememberScrollState())
      .padding(horizontal = 12.dp, vertical = 8.dp),
    verticalArrangement = Arrangement.spacedBy(10.dp),
  ) {
    Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
      Text("q${vm.numQubits}", style = MaterialTheme.typography.titleMedium)
      OutlinedButton(onClick = { vm.setQubitCount(vm.numQubits - 1) }, enabled = vm.numQubits > 2) { Text("−") }
      OutlinedButton(onClick = { vm.setQubitCount(vm.numQubits + 1) }, enabled = vm.numQubits < 20) { Text("+") }
      Text("${vm.ops.size} gates", style = MaterialTheme.typography.bodySmall)
    }
    GatePalette(vm)
    CircuitGrid(vm)
    TransportBar(vm)
    if (vm.totalSteps > 0) {
      Text("Step ${vm.currentStep} / ${vm.totalSteps}", style = MaterialTheme.typography.labelSmall)
      Slider(
        value = vm.currentStep.toFloat(),
        onValueChange = { vm.setStep(it.toInt()) },
        valueRange = 0f..vm.totalSteps.toFloat(),
        steps = (vm.totalSteps - 1).coerceAtLeast(0),
      )
    }
    Text(vm.status, style = MaterialTheme.typography.bodySmall)
    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
      OutlinedButton(onClick = { showExamples = true }) { Text("Examples") }
      OutlinedButton(onClick = { showSetup = true }) { Text("Setup") }
      OutlinedButton(onClick = { showSweep = true }) { Text("Angle sweep") }
      OutlinedButton(onClick = { importJson.launch(arrayOf("application/json", "text/*")) }) { Text("Import JSON") }
      OutlinedButton(onClick = { importQasm.launch(arrayOf("text/*", "*/*")) }) { Text("Import QASM") }
      OutlinedButton(onClick = { exportJson.launch("circuit.json") }) { Text("Export JSON") }
      OutlinedButton(onClick = { exportQasm.launch("circuit.qasm") }) { Text("Export QASM") }
      OutlinedButton(
        onClick = {
          clipboard.setPrimaryClip(ClipData.newPlainText("qasm", vm.exportQasmText()))
          vm.copied("QASM")
        },
      ) { Text("Copy QASM") }
      OutlinedButton(
        onClick = {
          clipboard.setPrimaryClip(ClipData.newPlainText("csv", vm.csvText()))
          vm.copied("CSV")
        },
      ) { Text("Copy CSV") }
      OutlinedButton(onClick = { showSave = true }) { Text("Save") }
    }
    ResultsPanel(vm)
  }

  if (showExamples) {
    ExamplesDialog(
      bundled = vm.examples,
      saved = vm.saved,
      onLoadAsset = {
        vm.loadAsset(it)
        onPresetLoaded(it.substringAfterLast('/').removeSuffix(".json"))
        showExamples = false
      },
      onLoadSaved = { vm.loadSaved(File(it)); showExamples = false },
      onDismiss = { showExamples = false },
    )
  }
  if (showSetup) {
    SetupDialog(vm, onDismiss = { showSetup = false })
  }
  if (showSweep) {
    SweepDialog(vm, onDismiss = { showSweep = false })
  }
  if (showSave) {
    AlertDialog(
      onDismissRequest = { showSave = false },
      title = { Text("Save circuit") },
      text = {
        OutlinedTextField(value = saveName, onValueChange = { saveName = it }, label = { Text("Name") })
      },
      confirmButton = {
        TextButton(onClick = { vm.saveCurrent(saveName); showSave = false }) { Text("Save") }
      },
      dismissButton = { TextButton(onClick = { showSave = false }) { Text("Cancel") } },
    )
  }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable
private fun TransportBar(vm: CircuitViewModel) {
  FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
    Button(onClick = { vm.undo() }) { Text("Undo") }
    Button(onClick = { vm.redo() }) { Text("Redo") }
    Button(onClick = { vm.resetSim() }) { Text("Reset") }
    Button(onClick = { vm.stepBack() }, enabled = vm.currentStep > 0) { Text("Back") }
    Button(onClick = { vm.stepForward() }, enabled = vm.currentStep < vm.totalSteps) { Text("Step") }
    Button(onClick = { vm.runAll() }) { Text("Run") }
    Button(onClick = { vm.sample() }) { Text("Sample") }
  }
}

@Composable
private fun ExamplesDialog(
  bundled: List<ExampleItem>,
  saved: List<ExampleItem>,
  onLoadAsset: (String) -> Unit,
  onLoadSaved: (String) -> Unit,
  onDismiss: () -> Unit,
) {
  AlertDialog(
    onDismissRequest = onDismiss,
    title = { Text("Examples") },
    text = {
      Column(Modifier.verticalScroll(rememberScrollState()), verticalArrangement = Arrangement.spacedBy(8.dp)) {
        bundled.groupBy { it.category }.forEach { (cat, items) ->
          Text(cat, style = MaterialTheme.typography.titleSmall)
          items.forEach { item ->
            TextButton(onClick = { item.assetPath?.let(onLoadAsset) }) {
              Text("${item.name} — ${item.description}", style = MaterialTheme.typography.bodySmall)
            }
          }
        }
        if (saved.isNotEmpty()) {
          Text("Saved", style = MaterialTheme.typography.titleSmall)
          saved.forEach { item ->
            TextButton(onClick = { item.assetPath?.let(onLoadSaved) }) { Text(item.name) }
          }
        }
      }
    },
    confirmButton = { TextButton(onClick = onDismiss) { Text("Close") } },
  )
}

@Composable
private fun SetupDialog(vm: CircuitViewModel, onDismiss: () -> Unit) {
  AlertDialog(
    onDismissRequest = onDismiss,
    title = { Text("Setup") },
    text = {
      Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        Text("Initial state", style = MaterialTheme.typography.labelMedium)
        Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
          listOf("AllZero", "AllOne", "Q0Plus").forEach { preset ->
            FilterChip(
              selected = vm.initialState == preset,
              onClick = { vm.setInitial(preset) },
              label = { Text(preset, style = MaterialTheme.typography.labelSmall) },
            )
          }
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
          FilterChip(
            selected = vm.autoRun,
            onClick = { vm.setAutoRunEnabled(!vm.autoRun) },
            label = { Text("Auto-run") },
          )
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
          FilterChip(
            selected = vm.collapseOnMeasure,
            onClick = { vm.setCollapse(!vm.collapseOnMeasure) },
            label = { Text("Measurement reuse (collapse)") },
          )
        }
        Row(verticalAlignment = Alignment.CenterVertically) {
          FilterChip(
            selected = vm.filterTiny,
            onClick = { vm.filterTiny = !vm.filterTiny },
            label = { Text("Hide < 0.1%") },
          )
        }
        Text("Shots ${vm.shotCount}", style = MaterialTheme.typography.labelSmall)
        Slider(
          value = vm.shotCount.toFloat(),
          onValueChange = { vm.shotCount = it.toInt().coerceIn(1, 100_000) },
          valueRange = 64f..8192f,
        )
        Text("Gate error ${"%.3f".format(vm.gateError)} (display mix)", style = MaterialTheme.typography.labelSmall)
        Slider(
          value = vm.gateError.toFloat(),
          onValueChange = { vm.gateError = it.toDouble() },
          valueRange = 0f..0.25f,
        )
      }
    },
    confirmButton = { TextButton(onClick = onDismiss) { Text("Done") } },
  )
}

@Composable
private fun SweepDialog(vm: CircuitViewModel, onDismiss: () -> Unit) {
  val parametric = vm.ops.filter { it.parametric }
  var selected by remember { mutableStateOf(parametric.firstOrNull()?.id) }
  var start by remember { mutableStateOf(0f) }
  var end by remember { mutableStateOf((Math.PI * 2).toFloat()) }
  var steps by remember { mutableStateOf(16f) }
  AlertDialog(
    onDismissRequest = onDismiss,
    title = { Text("Angle sweep") },
    text = {
      Column(verticalArrangement = Arrangement.spacedBy(8.dp)) {
        if (parametric.isEmpty()) {
          Text("Place a parametric gate (Rx, Ry, Rz, U, CRx…) first.")
        } else {
          parametric.forEach { op ->
            FilterChip(
              selected = selected == op.id,
              onClick = { selected = op.id },
              label = { Text("${op.kind} q${op.qubit} t${op.column + 1}") },
            )
          }
          Text("Steps ${steps.toInt()}")
          Slider(value = steps, onValueChange = { steps = it }, valueRange = 4f..48f)
        }
      }
    },
    confirmButton = {
      TextButton(
        onClick = {
          selected?.let { vm.runSweep(it, start.toDouble(), end.toDouble(), steps.toInt()) }
          vm.resultsTab = ResultsTab.Sweep
          onDismiss()
        },
        enabled = selected != null,
      ) { Text("Sweep") }
    },
    dismissButton = { TextButton(onClick = onDismiss) { Text("Cancel") } },
  )
}

private fun readUri(app: Application, uri: Uri): String =
  app.contentResolver.openInputStream(uri)!!.bufferedReader().use { it.readText() }

private fun writeUri(app: Application, uri: Uri, text: String) {
  app.contentResolver.openOutputStream(uri)!!.bufferedWriter().use { it.write(text) }
}
