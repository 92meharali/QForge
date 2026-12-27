package dev.meharali.qforge.ui

import androidx.compose.foundation.layout.padding
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.ExperimentalMaterial3Api
import androidx.compose.material3.IconButton
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.NavigationBar
import androidx.compose.material3.NavigationBarItem
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.material3.TopAppBar
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.lifecycle.viewmodel.compose.viewModel
import dev.meharali.qforge.ui.about.AboutScreen
import dev.meharali.qforge.ui.about.GateReferenceScreen
import dev.meharali.qforge.ui.about.rememberIsDarkTheme
import dev.meharali.qforge.ui.about.rememberThemePreference
import dev.meharali.qforge.ui.circuit.CircuitScreen
import dev.meharali.qforge.ui.profiles.ProfilesScreen
import dev.meharali.qforge.ui.tabs.QForgeLabPane
import dev.meharali.qforge.ui.tabs.QForgeTab
import dev.meharali.qforge.ui.theme.QForgeTheme
import dev.meharali.qforge.ui.wizard.WizardScreen

@OptIn(ExperimentalMaterial3Api::class)
@Composable
fun QForgeApp(vm: QForgeViewModel = viewModel()) {
  val pref = rememberThemePreference()
  val dark = rememberIsDarkTheme(pref)
  var menuOpen by remember { mutableStateOf(false) }

  QForgeTheme(darkTheme = dark) {
    Scaffold(
      topBar = {
        TopAppBar(
          title = {
            Text(
              when (vm.extra) {
                ExtrasEntryPoints.WIZARD -> "Wizard"
                ExtrasEntryPoints.PROFILES -> "Profiles"
                ExtrasEntryPoints.ABOUT -> "About"
                ExtrasEntryPoints.GATE_REFERENCE -> "Gate reference"
                else -> "QForge"
              },
            )
          },
          navigationIcon = {
            if (vm.extra != null) {
              TextButton(onClick = { vm.extra = null }) {
                Text("Back", style = MaterialTheme.typography.labelLarge)
              }
            }
          },
          actions = {
            IconButton(onClick = { menuOpen = true }) {
              Text("Menu", style = MaterialTheme.typography.labelMedium)
            }
            DropdownMenu(expanded = menuOpen, onDismissRequest = { menuOpen = false }) {
              ExtrasEntryPoints.menuLabels.forEach { (route, label) ->
                DropdownMenuItem(
                  text = { Text(label) },
                  onClick = {
                    vm.extra = route
                    menuOpen = false
                  },
                )
              }
            }
          },
        )
      },
      bottomBar = {
        if (vm.extra == null) {
          NavigationBar {
            QForgeTab.entries.forEach { tab ->
              NavigationBarItem(
                selected = vm.tab == tab,
                onClick = { vm.tab = tab },
                icon = { Text(tab.label.take(1), style = MaterialTheme.typography.labelLarge) },
                label = { Text(tab.label) },
              )
            }
          }
        }
      },
    ) { inner ->
      val pad = Modifier.padding(inner)
      when (vm.extra) {
        ExtrasEntryPoints.WIZARD ->
          WizardScreen(
            session = vm.session,
            presetId = vm.lastPresetId,
            modifier = pad,
          )
        ExtrasEntryPoints.PROFILES ->
          ProfilesScreen(
            session = vm.session,
            modifier = pad,
            onLoaded = { vm.extra = null; vm.tab = QForgeTab.Circuit },
          )
        ExtrasEntryPoints.ABOUT -> AboutScreen(themePreference = pref, modifier = pad)
        ExtrasEntryPoints.GATE_REFERENCE ->
          GateReferenceScreen(catalogJson = vm.session.gatesCatalogJson(), modifier = pad)
        else ->
          when (vm.tab) {
            QForgeTab.Circuit ->
              CircuitScreen(
                session = vm.session,
                modifier = pad,
                onPresetLoaded = { vm.lastPresetId = it },
              )
            QForgeTab.Code, QForgeTab.Vqe, QForgeTab.Qaoa ->
              QForgeLabPane(tab = vm.tab, session = vm.session, modifier = pad)
          }
      }
    }
  }
}
