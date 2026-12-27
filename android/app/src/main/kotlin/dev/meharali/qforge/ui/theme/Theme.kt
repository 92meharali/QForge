package dev.meharali.qforge.ui.theme

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

private val LightColors =
  lightColorScheme(
    primary = Ink,
    onPrimary = Paper,
    primaryContainer = PanelLight,
    onPrimaryContainer = Ink,
    secondary = Ink,
    onSecondary = Paper,
    secondaryContainer = PanelLight,
    onSecondaryContainer = Ink,
    tertiary = Ink,
    onTertiary = Paper,
    background = Paper,
    onBackground = Ink,
    surface = Paper,
    onSurface = Ink,
    surfaceVariant = PanelLight,
    onSurfaceVariant = Ink,
    outline = HairlineLight,
    outlineVariant = HairlineLight,
    error = Ink,
    onError = Paper,
    inverseSurface = Ink,
    inverseOnSurface = Paper,
    inversePrimary = Paper,
    scrim = Color(0x99000000),
  )

private val DarkColors =
  darkColorScheme(
    primary = Paper,
    onPrimary = Ink,
    primaryContainer = PanelDark,
    onPrimaryContainer = Paper,
    secondary = Paper,
    onSecondary = Ink,
    secondaryContainer = PanelDark,
    onSecondaryContainer = Paper,
    tertiary = Paper,
    onTertiary = Ink,
    background = Ink,
    onBackground = Paper,
    surface = Ink,
    onSurface = Paper,
    surfaceVariant = PanelDark,
    onSurfaceVariant = Paper,
    outline = HairlineDark,
    outlineVariant = HairlineDark,
    error = Paper,
    onError = Ink,
    inverseSurface = Paper,
    inverseOnSurface = Ink,
    inversePrimary = Ink,
    scrim = Color(0x99000000),
  )

@Composable
fun QForgeTheme(
  darkTheme: Boolean = isSystemInDarkTheme(),
  content: @Composable () -> Unit,
) {
  MaterialTheme(
    colorScheme = if (darkTheme) DarkColors else LightColors,
    typography = Typography,
    content = content,
  )
}
