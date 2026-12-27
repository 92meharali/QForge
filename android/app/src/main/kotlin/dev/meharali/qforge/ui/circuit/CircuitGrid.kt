package dev.meharali.qforge.ui.circuit

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.horizontalScroll
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.platform.LocalDensity
import androidx.compose.ui.text.drawText
import androidx.compose.ui.text.rememberTextMeasurer
import androidx.compose.ui.unit.dp

@Composable
fun CircuitGrid(vm: CircuitViewModel, modifier: Modifier = Modifier) {
  val n = vm.numQubits
  val cols = vm.timeColumns
  val cell = 44.dp
  val label = 36.dp
  val header = 22.dp
  val density = LocalDensity.current
  val cellPx = with(density) { cell.toPx() }
  val labelPx = with(density) { label.toPx() }
  val headerPx = with(density) { header.toPx() }
  val ink = MaterialTheme.colorScheme.onSurface
  val line = MaterialTheme.colorScheme.outline
  val hi = MaterialTheme.colorScheme.primary.copy(alpha = 0.18f)
  val measurer = rememberTextMeasurer()
  val style = MaterialTheme.typography.labelSmall.copy(color = ink)

  Canvas(
    modifier
      .horizontalScroll(rememberScrollState())
      .width(label + cell * cols)
      .height(header + cell * n)
      .pointerInput(n, cols, vm.ops, vm.selectedKind, vm.eraser, vm.pendingQubit) {
        detectTapGestures { pos ->
          if (pos.x < labelPx || pos.y < headerPx) return@detectTapGestures
          val q = ((pos.y - headerPx) / cellPx).toInt()
          val c = ((pos.x - labelPx) / cellPx).toInt()
          if (q in 0 until n && c in 0 until cols) vm.onCellTap(q, c)
        }
      },
  ) {
    val highlight = vm.sim.highlightColumn
    if (highlight in 0 until cols) {
      drawRect(
        color = hi,
        topLeft = Offset(labelPx + highlight * cellPx, headerPx),
        size = Size(cellPx, n * cellPx),
      )
    }
    val pendingQ = vm.pendingQubit
    val pendingC = vm.pendingColumn
    if (pendingQ != null && pendingC != null) {
      drawRect(
        color = ink.copy(alpha = 0.12f),
        topLeft = Offset(labelPx + pendingC * cellPx, headerPx + pendingQ * cellPx),
        size = Size(cellPx, cellPx),
      )
    }
    for (q in 0 until n) {
      val y = headerPx + q * cellPx + cellPx / 2f
      drawLine(line, Offset(labelPx, y), Offset(labelPx + cols * cellPx, y), strokeWidth = 1.5f)
      val labelLayout = measurer.measure("q$q", style)
      drawText(labelLayout, topLeft = Offset(6f, y - labelLayout.size.height / 2f))
    }
    for (c in 0 until cols) {
      val x = labelPx + c * cellPx
      val hdr = measurer.measure("t${c + 1}", style)
      drawText(hdr, topLeft = Offset(x + (cellPx - hdr.size.width) / 2f, 4f))
    }
    vm.ops.forEach { op ->
      val x = labelPx + op.column * cellPx + cellPx / 2f
      fun rowCenter(q: Int) = headerPx + q * cellPx + cellPx / 2f
      val qubits = listOfNotNull(
        op.qubit,
        op.qubit2.takeIf { it >= 0 },
        op.qubit3.takeIf { it >= 0 },
      )
      if (qubits.size >= 2) {
        val y0 = rowCenter(qubits.min())
        val y1 = rowCenter(qubits.max())
        drawLine(ink, Offset(x, y0), Offset(x, y1), strokeWidth = 3f)
      }
      fun box(q: Int, text: String, circle: Boolean = false) {
        val y = rowCenter(q)
        val s = cellPx * 0.62f
        if (circle) {
          drawCircle(ink, radius = 7f, center = Offset(x, y))
        } else {
          drawRect(
            color = ink,
            topLeft = Offset(x - s / 2f, y - s / 2f),
            size = Size(s, s),
            style = Stroke(width = 2f),
          )
          val t = measurer.measure(text, style)
          drawText(t, topLeft = Offset(x - t.size.width / 2f, y - t.size.height / 2f))
        }
      }
      when {
        op.kind == "SWAP" -> {
          box(op.qubit, "×")
          box(op.qubit2, "×")
        }
        op.numQubits == 2 -> {
          box(op.qubit, "", circle = true)
          box(op.qubit2, op.kind)
        }
        op.numQubits == 3 -> {
          box(op.qubit, "", circle = true)
          box(op.qubit2, "", circle = true)
          box(op.qubit3, op.kind)
        }
        else -> box(op.qubit, op.kind)
      }
    }
  }
}
