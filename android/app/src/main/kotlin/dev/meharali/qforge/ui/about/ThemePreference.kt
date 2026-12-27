package dev.meharali.qforge.ui.about

import android.content.Context
import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Row
import androidx.compose.material3.FilterChip
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import kotlinx.coroutines.flow.MutableStateFlow
import kotlinx.coroutines.flow.StateFlow
import kotlinx.coroutines.flow.asStateFlow

/** Dark / light / system. Circuit has no theme toggle yet, so extras own this preference. */
enum class ThemeMode {
  System,
  Light,
  Dark,
}

class ThemePreference(context: Context) {
  private val prefs = context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
  private val _mode = MutableStateFlow(read())
  val mode: StateFlow<ThemeMode> = _mode.asStateFlow()

  fun setMode(mode: ThemeMode) {
    prefs.edit().putString(KEY, mode.name).apply()
    _mode.value = mode
  }

  private fun read(): ThemeMode {
    val raw = prefs.getString(KEY, ThemeMode.System.name) ?: ThemeMode.System.name
    return runCatching { ThemeMode.valueOf(raw) }.getOrDefault(ThemeMode.System)
  }

  companion object {
    private const val PREFS = "qforge_theme"
    private const val KEY = "mode"
  }
}

@Composable
fun rememberThemePreference(): ThemePreference {
  val context = LocalContext.current
  return remember { ThemePreference(context) }
}

@Composable
fun rememberIsDarkTheme(preference: ThemePreference): Boolean {
  val mode by preference.mode.collectAsState()
  val systemDark = isSystemInDarkTheme()
  return when (mode) {
    ThemeMode.Dark -> true
    ThemeMode.Light -> false
    ThemeMode.System -> systemDark
  }
}

@Composable
fun rememberIsDarkTheme(): Boolean = rememberIsDarkTheme(rememberThemePreference())

@Composable
fun ThemeToggle(preference: ThemePreference, modifier: Modifier = Modifier) {
  val mode by preference.mode.collectAsState()
  Row(modifier, horizontalArrangement = Arrangement.spacedBy(8.dp)) {
    ThemeMode.entries.forEach { option ->
      FilterChip(
        selected = mode == option,
        onClick = { preference.setMode(option) },
        label = { Text(option.name) },
      )
    }
  }
}
