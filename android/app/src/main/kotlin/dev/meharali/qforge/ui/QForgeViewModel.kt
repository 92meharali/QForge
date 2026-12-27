package dev.meharali.qforge.ui

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.ViewModel
import dev.meharali.qforge.QForgeSession
import dev.meharali.qforge.ui.tabs.QForgeTab

class QForgeViewModel : ViewModel() {
  val session = QForgeSession()
  var tab by mutableStateOf(QForgeTab.Circuit)
  var extra by mutableStateOf<String?>(null)
  var lastPresetId by mutableStateOf<String?>(null)

  override fun onCleared() {
    session.close()
    super.onCleared()
  }
}
