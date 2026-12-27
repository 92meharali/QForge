package dev.meharali.qforge.ui.circuit

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.unit.dp
import dev.meharali.qforge.ui.theme.heatColor

@Composable
fun BlochSphere(view: QubitBloch, modifier: Modifier = Modifier) {
  val ink = MaterialTheme.colorScheme.onSurface
  Canvas(modifier.size(56.dp)) {
    val r = size.minDimension / 2f - 3f
    val c = Offset(size.width / 2f, size.height / 2f)
    drawCircle(ink, radius = r, center = c, style = Stroke(width = 1.5f))
    drawLine(ink.copy(alpha = 0.35f), Offset(c.x - r, c.y), Offset(c.x + r, c.y), 1f)
    drawLine(ink.copy(alpha = 0.35f), Offset(c.x, c.y - r), Offset(c.x, c.y + r), 1f)
    val tip = Offset(
      c.x + (view.blochX * r).toFloat(),
      c.y - (view.blochY * r).toFloat(),
    )
    val zTint = heatColor((view.blochZ + 1.0) / 2.0)
    drawLine(zTint, c, tip, strokeWidth = 3f)
    drawCircle(zTint, radius = 5f, center = tip)
  }
}
