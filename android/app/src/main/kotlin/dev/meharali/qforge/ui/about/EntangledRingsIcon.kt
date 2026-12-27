package dev.meharali.qforge.ui.about

import androidx.compose.foundation.Canvas
import androidx.compose.foundation.layout.size
import androidx.compose.material3.MaterialTheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp

/** Two interlocking rings (Bell pair) used on About, matching the desktop phi-mark spirit. */
@Composable
fun EntangledRingsIcon(modifier: Modifier = Modifier, size: Dp = 56.dp) {
  val color = MaterialTheme.colorScheme.onSurface
  Canvas(modifier.size(size)) {
    val stroke = size.toPx() * 0.08f
    val r = size.toPx() * 0.28f
    val y = this.size.height * 0.52f
    val left = Offset(this.size.width * 0.36f, y)
    val right = Offset(this.size.width * 0.64f, y)
    drawCircle(color = color, radius = r, center = left, style = Stroke(width = stroke, cap = StrokeCap.Round))
    drawCircle(color = color, radius = r, center = right, style = Stroke(width = stroke, cap = StrokeCap.Round))
  }
}
