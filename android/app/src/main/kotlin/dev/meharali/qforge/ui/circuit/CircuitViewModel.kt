package dev.meharali.qforge.ui.circuit

import android.app.Application
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableDoubleStateOf
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import androidx.lifecycle.ViewModel
import androidx.lifecycle.ViewModelProvider
import dev.meharali.qforge.QForgeSession
import java.io.File

class CircuitViewModel(
  application: Application,
  private val session: QForgeSession,
) : AndroidViewModel(application) {

  var catalog by mutableStateOf(emptyList<GateInfo>())
    private set
  var ops by mutableStateOf(emptyList<CircuitOp>())
    private set
  var description by mutableStateOf("")
    private set
  var sim by mutableStateOf(SimState(0, 0, -1, emptyList()))
    private set
  var bloch by mutableStateOf(emptyList<QubitBloch>())
    private set
  var shots by mutableStateOf(emptyList<ShotBin>())
    private set
  var status by mutableStateOf("Tap a gate, then a cell.")
    private set
  var examples by mutableStateOf(emptyList<ExampleItem>())
    private set
  var saved by mutableStateOf(emptyList<ExampleItem>())
    private set
  var sweep by mutableStateOf(emptyList<SweepPoint>())
    private set

  var selectedKind by mutableStateOf("H")
  var eraser by mutableStateOf(false)
  var rotationParam by mutableDoubleStateOf(1.5707963267948966)
  var shotCount by mutableIntStateOf(1024)
  var filterTiny by mutableStateOf(true)
  var autoRun by mutableStateOf(true)
  var collapseOnMeasure by mutableStateOf(false)
  var initialState by mutableStateOf("AllZero")
  var gateError by mutableDoubleStateOf(0.0)
  var pinnedIndex by mutableStateOf<Int?>(null)
  var resultsTab by mutableStateOf(ResultsTab.Chances)

  var pendingQubit by mutableStateOf<Int?>(null)
    private set
  var pendingQubit2 by mutableStateOf<Int?>(null)
    private set
  var pendingColumn by mutableStateOf<Int?>(null)
    private set

  val pendingHint: String
    get() {
      if (eraser) return "Erase: tap a cell to remove its gate."
      val info = catalog.firstOrNull { it.kind == selectedKind } ?: return "Select a gate."
      return when {
        info.numQubits == 3 && pendingQubit == null -> "CCX: tap first control."
        info.numQubits == 3 && pendingQubit2 == null -> "CCX: tap second control."
        info.numQubits == 3 -> "CCX: tap target."
        info.numQubits == 2 && pendingQubit == null -> "${info.name}: tap control, then target."
        info.numQubits == 2 -> "${info.name}: tap target."
        else -> "Tap a cell to place ${info.name}."
      }
    }

  init {
    runCatching {
      catalog = parseGateCatalog(session.gatesCatalogJson()).filter { it.kind != "I" }
      session.setAutoRun(true)
      refreshExamples()
      refresh()
    }.onFailure { status = it.message ?: "init failed" }
  }

  val numQubits: Int get() = session.numQubits
  val currentStep: Int get() = sim.currentStep
  val totalSteps: Int get() = sim.totalSteps
  val timeColumns: Int get() = maxOf(8, (ops.maxOfOrNull { it.column } ?: -1) + 3)

  fun selectGate(kind: String) {
    selectedKind = kind
    eraser = false
    clearPending()
    status = pendingHint
  }

  fun selectEraser() {
    eraser = true
    clearPending()
    status = pendingHint
  }

  fun onCellTap(qubit: Int, column: Int) {
    runCatching {
      if (eraser) {
        val op = opAt(qubit, column) ?: return
        session.removeGate(op.id)
        refresh("Removed ${op.name}.")
        return
      }
      val info = catalog.firstOrNull { it.kind == selectedKind } ?: return
      when (info.numQubits) {
        3 -> placeCcx(qubit, column)
        2 -> placeTwoQubit(info, qubit, column)
        else -> {
          session.addGate(selectedKind, column, qubit, -1, -1, rotationParam, 0.0, 0.0)
          refresh("Placed ${info.name}.")
        }
      }
    }.onFailure { status = it.message ?: "place failed" }
  }

  fun setQubitCount(n: Int) {
    runCatching {
      session.numQubits = n.coerceIn(2, 20)
      refresh("Qubits set to ${session.numQubits}.")
    }.onFailure { status = it.message ?: "qubit change failed" }
  }

  fun undo() = mutate { if (session.undo()) "Undo." else "Nothing to undo." }
  fun redo() = mutate { if (session.redo()) "Redo." else "Nothing to redo." }
  fun runAll() = mutate { session.run(); "Ran full circuit." }
  fun stepForward() = mutate { session.stepForward(); "Step forward." }
  fun stepBack() = mutate { session.stepBack(); "Step back." }
  fun resetSim() = mutate { session.reset(); "Reset." }
  fun setStep(step: Int) = mutate { session.setStep(step); null }

  fun setAutoRunEnabled(value: Boolean) {
    autoRun = value
    session.setAutoRun(value)
    if (value) runAll()
  }

  fun setCollapse(value: Boolean) {
    collapseOnMeasure = value
    session.setCollapseOnMeasure(value)
    refresh()
  }

  fun setInitial(preset: String) {
    initialState = preset
    session.initialState = preset
    refresh("Initial state $preset.")
  }

  fun sample() {
    runCatching {
      shots = parseShots(session.sampleShotsJson(shotCount))
      status = "Sampled $shotCount shots."
    }.onFailure { status = it.message ?: "sample failed" }
  }

  fun loadAsset(path: String) {
    runCatching {
      val json = getApplication<Application>().assets.open(path).bufferedReader().use { it.readText() }
      session.importJson(json)
      refresh("Loaded ${path.substringAfterLast('/')}.")
    }.onFailure { status = it.message ?: "load failed" }
  }

  fun loadSaved(file: File) {
    runCatching {
      session.importJson(file.readText())
      refresh("Loaded ${file.name}.")
    }.onFailure { status = it.message ?: "load failed" }
  }

  fun saveCurrent(name: String) {
    runCatching {
      val dir = savedDir()
      dir.mkdirs()
      val safe = name.ifBlank { "circuit" }.replace(Regex("[^A-Za-z0-9_-]"), "_")
      File(dir, "$safe.json").writeText(session.exportJson())
      refreshExamples()
      status = "Saved $safe.json"
    }.onFailure { status = it.message ?: "save failed" }
  }

  fun importText(jsonOrQasm: String, qasm: Boolean) {
    runCatching {
      if (qasm) session.importQasm(jsonOrQasm) else session.importJson(jsonOrQasm)
      refresh(if (qasm) "Imported OpenQASM." else "Imported JSON.")
    }.onFailure { status = it.message ?: "import failed" }
  }

  fun exportJsonText(): String = session.exportJson()
  fun exportQasmText(): String = session.exportQasm()

  fun copied(what: String) {
    status = "Copied $what."
  }

  fun csvText(): String {
    val header = "label,index,probability,phase,re,im"
    val rows = displayedAmplitudes().joinToString("\n") {
      "${it.label},${it.index},${it.probability},${it.phase},${it.re},${it.im}"
    }
    return "$header\n$rows"
  }

  fun runSweep(opId: Int, start: Double, end: Double, steps: Int) {
    runCatching {
      sweep = parseSweep(session.sweepParamJson(opId, start, end, steps))
      status = "Swept gate $opId."
    }.onFailure { status = it.message ?: "sweep failed" }
  }

  fun displayedAmplitudes(): List<Amplitude> {
    val dim = 1 shl numQubits
    val err = gateError.coerceIn(0.0, 1.0)
    val thresh = if (filterTiny) 0.001 else 0.0
    return sim.amplitudes.map { amp ->
      val mixed = (1.0 - err) * amp.probability + err / dim.toDouble()
      amp.copy(probability = mixed)
    }.filter { it.probability >= thresh }
      .sortedByDescending { it.probability }
      .take(128)
  }

  fun displayedBloch(): List<QubitBloch> {
    val err = gateError.coerceIn(0.0, 1.0)
    if (err == 0.0) return bloch
    return bloch.map {
      it.copy(
        probZero = (1 - err) * it.probZero + err * 0.5,
        probOne = (1 - err) * it.probOne + err * 0.5,
        blochX = it.blochX * (1 - err),
        blochY = it.blochY * (1 - err),
        blochZ = it.blochZ * (1 - err),
      )
    }
  }

  fun opAt(qubit: Int, column: Int): CircuitOp? =
    ops.firstOrNull { op ->
      op.column == column &&
        (op.qubit == qubit || op.qubit2 == qubit || op.qubit3 == qubit)
    }

  private fun placeTwoQubit(info: GateInfo, qubit: Int, column: Int) {
    val p = pendingQubit
    val col = pendingColumn
    if (p == null) {
      pendingQubit = qubit
      pendingColumn = column
      status = pendingHint
      return
    }
    if (col != null && column != col) {
      status = "Use the same time column for control and target."
      return
    }
    if (p == qubit) {
      status = "Control and target must differ."
      clearPending()
      return
    }
    session.addGate(info.kind, col ?: column, p, qubit, -1, rotationParam, 0.0, 0.0)
    clearPending()
    refresh("Placed ${info.name}.")
  }

  private fun placeCcx(qubit: Int, column: Int) {
    val c1 = pendingQubit
    val c2 = pendingQubit2
    val col = pendingColumn
    if (c1 == null) {
      pendingQubit = qubit
      pendingColumn = column
      status = pendingHint
      return
    }
    if (c2 == null) {
      if (col != null && column != col) {
        status = "CCX: use the same time column."
        return
      }
      if (qubit == c1) {
        status = "CCX: controls must differ."
        return
      }
      pendingQubit2 = qubit
      status = pendingHint
      return
    }
    if (col != null && column != col) {
      status = "CCX: use the same time column."
      return
    }
    session.addGate("CCX", col ?: column, c1, c2, qubit, 0.0, 0.0, 0.0)
    clearPending()
    refresh("Placed Toffoli.")
  }

  private fun clearPending() {
    pendingQubit = null
    pendingQubit2 = null
    pendingColumn = null
  }

  private fun mutate(block: () -> String?) {
    runCatching {
      val msg = block()
      refresh(msg)
    }.onFailure { status = it.message ?: "failed" }
  }

  private fun refresh(message: String? = null) {
    val (n, desc, parsedOps) = parseCircuitOps(session.circuitJson())
    ops = parsedOps
    description = desc
    val thresh = when {
      filterTiny -> 0.001
      numQubits >= 12 -> 1e-6
      else -> 1e-15
    }
    sim = parseSimState(session.stateJson(thresh))
    bloch = parseQubitViews(session.qubitViewsJson())
    if (message != null) status = message
    else if (n >= 0) Unit
  }

  private fun refreshExamples() {
    val app = getApplication<Application>()
    val bundled = app.assets.list("presets")?.mapNotNull { name ->
      val path = "presets/$name"
      runCatching {
        val json = app.assets.open(path).bufferedReader().use { it.readText() }
        parsePresetMeta(json, path)
      }.getOrNull()
    } ?: emptyList()
    examples = bundled.sortedBy { it.category + it.name }
    val files = savedDir().listFiles()?.filter { it.extension == "json" } ?: emptyList()
    saved = files.map { ExampleItem(it.nameWithoutExtension, "Saved", "Saved on device", it.absolutePath) }
  }

  private fun savedDir() = File(getApplication<Application>().filesDir, "saved_circuits")

  class Factory(
    private val application: Application,
    private val session: QForgeSession,
  ) : ViewModelProvider.Factory {
    @Suppress("UNCHECKED_CAST")
    override fun <T : ViewModel> create(modelClass: Class<T>): T =
      CircuitViewModel(application, session) as T
  }
}

enum class ResultsTab { Chances, Phases, Bloch, Sample, Sweep }
