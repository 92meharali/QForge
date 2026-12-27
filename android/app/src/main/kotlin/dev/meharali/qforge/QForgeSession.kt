package dev.meharali.qforge

/**
 * Kotlin face of the native C++ session. Compose Circuit / Code / VQE / QAOA screens
 * should drive quantum-core through this class. Structured payloads are JSON strings
 * so later UI can parse them without extra JNI types.
 */
class QForgeSession : AutoCloseable {
  private var nativeHandle: Long = nativeCreate()

  init {
    check(nativeHandle != 0L) { "failed to create native session" }
  }

  val version: String
    get() = nativeVersion(handle())

  var numQubits: Int
    get() = nativeNumQubits(handle())
    set(value) = nativeSetNumQubits(handle(), value)

  fun addGate(
    kind: String,
    column: Int,
    qubit: Int,
    qubit2: Int = -1,
    qubit3: Int = -1,
    param1: Double = 0.0,
    param2: Double = 0.0,
    param3: Double = 0.0,
  ): Int = nativeAddGate(handle(), kind, column, qubit, qubit2, qubit3, param1, param2, param3)

  fun removeGate(id: Int): Boolean = nativeRemoveGate(handle(), id)

  fun clearCircuit() = nativeClearCircuit(handle())

  fun setGateParams(id: Int, param1: Double, param2: Double = 0.0, param3: Double = 0.0) =
    nativeSetGateParams(handle(), id, param1, param2, param3)

  fun gateCount(): Int = nativeGateCount(handle())

  fun depth(): Int = nativeDepth(handle())

  fun numColumns(): Int = nativeNumColumns(handle())

  fun undo(): Boolean = nativeUndo(handle())

  fun redo(): Boolean = nativeRedo(handle())

  fun circuitJson(): String = nativeCircuitJson(handle())

  fun importCircuitJson(json: String) = nativeImportCircuitJson(handle(), json)

  fun gatesCatalogJson(): String = nativeGatesCatalogJson(handle())

  fun setAutoRun(enabled: Boolean) = nativeSetAutoRun(handle(), enabled)

  var initialState: String
    get() = nativeInitialState(handle())
    set(value) = nativeSetInitialState(handle(), value)

  fun setCollapseOnMeasure(collapse: Boolean) = nativeSetCollapseOnMeasure(handle(), collapse)

  fun run() = nativeRun(handle())

  fun stepForward() = nativeStepForward(handle())

  fun stepBack() = nativeStepBack(handle())

  fun reset() = nativeReset(handle())

  fun setStep(step: Int) = nativeSetStep(handle(), step)

  fun currentStep(): Int = nativeCurrentStep(handle())

  fun totalSteps(): Int = nativeTotalSteps(handle())

  fun highlightColumn(): Int = nativeHighlightColumn(handle())

  @JvmOverloads
  fun stateJson(threshold: Double = 0.0): String = nativeStateJson(handle(), threshold)

  fun qubitViewsJson(): String = nativeQubitViewsJson(handle())

  fun sampleShotsJson(shots: Int): String = nativeSampleShotsJson(handle(), shots)

  fun sweepParamJson(opId: Int, start: Double, end: Double, steps: Int): String =
    nativeSweepParamJson(handle(), opId, start, end, steps)

  fun exportJson(): String = nativeExportJson(handle())

  fun importJson(json: String) = nativeImportJson(handle(), json)

  fun exportQasm(): String = nativeExportQasm(handle())

  fun importQasm(qasm: String) = nativeImportQasm(handle(), qasm)

  fun qasmUnsupportedCount(): Int = nativeQasmUnsupportedCount(handle())

  fun exportQiskit(): String = nativeExportCode(handle(), "qiskit")

  fun exportPennyLane(): String = nativeExportCode(handle(), "pennylane")

  fun vqeConfigure(json: String) = nativeVqeConfigure(handle(), json)

  fun vqeRun(maxIters: Int = 20): String = nativeVqeRun(handle(), maxIters)

  fun vqeResultJson(): String = nativeVqeResultJson(handle())

  fun vqeOpenCircuit() = nativeVqeOpenCircuit(handle())

  fun qaoaConfigure(json: String) = nativeQaoaConfigure(handle(), json)

  fun qaoaRun(maxIters: Int = 20): String = nativeQaoaRun(handle(), maxIters)

  fun qaoaResultJson(): String = nativeQaoaResultJson(handle())

  fun qaoaOpenCircuit() = nativeQaoaOpenCircuit(handle())

  fun description(): String = nativeDescription(handle())

  override fun close() {
    if (nativeHandle != 0L) {
      nativeDestroy(nativeHandle)
      nativeHandle = 0L
    }
  }

  private fun handle(): Long {
    check(nativeHandle != 0L) { "session is closed" }
    return nativeHandle
  }

  private external fun nativeCreate(): Long

  private external fun nativeDestroy(handle: Long)

  private external fun nativeVersion(handle: Long): String

  private external fun nativeNumQubits(handle: Long): Int

  private external fun nativeSetNumQubits(handle: Long, n: Int)

  private external fun nativeAddGate(
    handle: Long,
    kind: String,
    column: Int,
    qubit: Int,
    qubit2: Int,
    qubit3: Int,
    param1: Double,
    param2: Double,
    param3: Double,
  ): Int

  private external fun nativeRemoveGate(handle: Long, id: Int): Boolean

  private external fun nativeClearCircuit(handle: Long)

  private external fun nativeSetGateParams(handle: Long, id: Int, p1: Double, p2: Double, p3: Double)

  private external fun nativeGateCount(handle: Long): Int

  private external fun nativeDepth(handle: Long): Int

  private external fun nativeNumColumns(handle: Long): Int

  private external fun nativeUndo(handle: Long): Boolean

  private external fun nativeRedo(handle: Long): Boolean

  private external fun nativeCircuitJson(handle: Long): String

  private external fun nativeImportCircuitJson(handle: Long, json: String)

  private external fun nativeGatesCatalogJson(handle: Long): String

  private external fun nativeSetAutoRun(handle: Long, enabled: Boolean)

  private external fun nativeSetInitialState(handle: Long, preset: String)

  private external fun nativeInitialState(handle: Long): String

  private external fun nativeSetCollapseOnMeasure(handle: Long, collapse: Boolean)

  private external fun nativeRun(handle: Long)

  private external fun nativeStepForward(handle: Long)

  private external fun nativeStepBack(handle: Long)

  private external fun nativeReset(handle: Long)

  private external fun nativeSetStep(handle: Long, step: Int)

  private external fun nativeCurrentStep(handle: Long): Int

  private external fun nativeTotalSteps(handle: Long): Int

  private external fun nativeHighlightColumn(handle: Long): Int

  private external fun nativeStateJson(handle: Long, threshold: Double): String

  private external fun nativeQubitViewsJson(handle: Long): String

  private external fun nativeSampleShotsJson(handle: Long, shots: Int): String

  private external fun nativeSweepParamJson(
    handle: Long,
    opId: Int,
    start: Double,
    end: Double,
    steps: Int,
  ): String

  private external fun nativeExportJson(handle: Long): String

  private external fun nativeImportJson(handle: Long, json: String)

  private external fun nativeExportQasm(handle: Long): String

  private external fun nativeImportQasm(handle: Long, qasm: String)

  private external fun nativeQasmUnsupportedCount(handle: Long): Int

  private external fun nativeExportCode(handle: Long, dialect: String): String

  private external fun nativeVqeConfigure(handle: Long, json: String)

  private external fun nativeVqeRun(handle: Long, maxIters: Int): String

  private external fun nativeVqeResultJson(handle: Long): String

  private external fun nativeVqeOpenCircuit(handle: Long)

  private external fun nativeQaoaConfigure(handle: Long, json: String)

  private external fun nativeQaoaRun(handle: Long, maxIters: Int): String

  private external fun nativeQaoaResultJson(handle: Long): String

  private external fun nativeQaoaOpenCircuit(handle: Long)

  private external fun nativeDescription(handle: Long): String

  companion object {
    init {
      System.loadLibrary("qforge")
    }
  }
}
