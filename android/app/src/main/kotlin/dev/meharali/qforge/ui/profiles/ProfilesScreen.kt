package dev.meharali.qforge.ui.profiles

import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.text.input.PasswordVisualTransformation
import androidx.compose.ui.unit.dp
import dev.meharali.qforge.QForgeSession

@Composable
fun ProfilesScreen(
  session: QForgeSession,
  modifier: Modifier = Modifier,
  onLoaded: () -> Unit = {},
) {
  val context = LocalContext.current
  val store = remember { ProfileStore(context) }
  var profiles by remember { mutableStateOf(store.list()) }
  var name by remember { mutableStateOf("") }
  var password by remember { mutableStateOf("") }
  var unlockId by remember { mutableStateOf<String?>(null) }
  var unlockPassword by remember { mutableStateOf("") }
  var message by remember { mutableStateOf<String?>(null) }
  var error by remember { mutableStateOf<String?>(null) }

  fun refresh() {
    profiles = store.list()
  }

  Column(
    modifier = modifier.fillMaxSize().padding(16.dp).verticalScroll(rememberScrollState()),
    verticalArrangement = Arrangement.spacedBy(12.dp),
  ) {
    Text("Profiles", style = MaterialTheme.typography.headlineSmall)
    Text(
      "Optional local save. Circuit JSON stays unencrypted. A password, if set, is checked with PBKDF2-HMAC-SHA256 (100000 iterations) like desktop profiles.cpp.",
      style = MaterialTheme.typography.bodyMedium,
    )
    OutlinedTextField(
      value = name,
      onValueChange = { name = it },
      modifier = Modifier.fillMaxWidth(),
      label = { Text("Name") },
      singleLine = true,
    )
    OutlinedTextField(
      value = password,
      onValueChange = { password = it },
      modifier = Modifier.fillMaxWidth(),
      label = { Text("Password (optional)") },
      singleLine = true,
      visualTransformation = PasswordVisualTransformation(),
    )
    Button(
      onClick = {
        error = null
        runCatching {
          store.save(name, session.exportJson(), password)
          name = ""
          password = ""
          refresh()
          message = "Saved."
        }.onFailure { error = it.message }
      },
    ) {
      Text("Save current circuit")
    }
    HorizontalDivider()
    Text("Saved circuits", style = MaterialTheme.typography.titleMedium)
    if (profiles.isEmpty()) {
      Text("No profiles yet.", style = MaterialTheme.typography.bodyMedium)
    }
    profiles.forEach { profile ->
      Column(Modifier.fillMaxWidth().padding(vertical = 8.dp)) {
        Text(profile.name, style = MaterialTheme.typography.titleSmall)
        Text(
          if (profile.hasPassword) "Password required" else "No password",
          style = MaterialTheme.typography.labelMedium,
        )
        Row(horizontalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.padding(top = 4.dp)) {
          OutlinedButton(
            onClick = {
              error = null
              if (profile.hasPassword) {
                unlockId = profile.id
                unlockPassword = ""
              } else {
                runCatching {
                  session.importJson(store.unlock(profile.id, ""))
                  message = "Loaded ${profile.name}."
                  onLoaded()
                }.onFailure { error = it.message }
              }
            },
          ) {
            Text("Load")
          }
          OutlinedButton(
            onClick = {
              store.delete(profile.id)
              if (unlockId == profile.id) unlockId = null
              refresh()
            },
          ) {
            Text("Delete")
          }
        }
      }
    }
    if (unlockId != null) {
      HorizontalDivider()
      Text("Unlock", style = MaterialTheme.typography.titleSmall)
      OutlinedTextField(
        value = unlockPassword,
        onValueChange = { unlockPassword = it },
        modifier = Modifier.fillMaxWidth(),
        label = { Text("Password") },
        singleLine = true,
        visualTransformation = PasswordVisualTransformation(),
      )
      Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        Button(
          onClick = {
            error = null
            runCatching {
              session.importJson(store.unlock(unlockId!!, unlockPassword))
              val loaded = profiles.find { it.id == unlockId }?.name ?: "circuit"
              unlockId = null
              unlockPassword = ""
              message = "Loaded $loaded."
              onLoaded()
            }.onFailure { error = it.message }
          },
        ) {
          Text("Unlock")
        }
        OutlinedButton(onClick = { unlockId = null }) { Text("Cancel") }
      }
    }
    error?.let { Text(it, color = MaterialTheme.colorScheme.error) }
    message?.let { Text(it, modifier = Modifier.clickable { message = null }) }
  }
}
