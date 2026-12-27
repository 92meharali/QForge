package dev.meharali.qforge.ui.vqe

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.unit.dp

@Composable
fun EnergyCurve(energies: List<Double>, modifier: Modifier = Modifier) {
  val line = MaterialTheme.colorScheme.primary
  val axis = MaterialTheme.colorScheme.outline
  Canvas(modifier = modifier.fillMaxWidth().height(160.dp)) {
    drawRect(color = axis, topLeft = Offset.Zero, size = size, style = Stroke(width = 1f))
    if (energies.size < 2) return@Canvas
    val min = energies.minOrNull() ?: return@Canvas
    val max = energies.maxOrNull() ?: return@Canvas
    val span = (max - min).let { if (it < 1e-12) 1.0 else it }
    val dx = size.width / (energies.lastIndex).coerceAtLeast(1)
    val path = Path()
    energies.forEachIndexed { i, e ->
      val x = i * dx
      val y = size.height - (((e - min) / span) * size.height).toFloat()
      if (i == 0) path.moveTo(x, y) else path.lineTo(x, y)
    }
    drawPath(path, color = line, style = Stroke(width = 4f))
  }
}
