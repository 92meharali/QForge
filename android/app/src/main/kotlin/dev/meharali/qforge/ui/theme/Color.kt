package dev.meharali.qforge.ui.theme

import androidx.compose.ui.graphics.Color
import kotlin.math.PI

val Ink = Color(0xFF000000)
val Paper = Color(0xFFFFFFFF)
val InkMuted = Color(0xFF6E6E6E)
val HairlineLight = Color(0xFFD0D0D0)
val HairlineDark = Color(0xFF3A3A3A)
val PanelLight = Color(0xFFF4F4F4)
val PanelDark = Color(0xFF161616)

fun phaseHue(phase: Double): Color {
  val turns = ((phase / (2.0 * PI)) % 1.0 + 1.0) % 1.0
  return Color.hsv((turns * 360.0).toFloat(), 0.72f, 0.92f)
}

fun heatColor(t: Double): Color {
  val x = t.coerceIn(0.0, 1.0).toFloat()
  return Color.hsv(220f * (1f - x), 0.75f, 0.35f + 0.65f * x)
}
