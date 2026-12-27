package dev.meharali.qforge.ui.profiles

import android.content.Context
import org.json.JSONObject
import java.io.File
import java.util.UUID

data class ProfileRecord(
  val id: String,
  val name: String,
  val hasPassword: Boolean,
  val createdAtEpochMs: Long,
)

/**
 * Local profiles under app-private storage.
 *
 * `{id}.json` — circuit JSON, unencrypted (same as desktop).
 * `{id}.meta.json` — name, PBKDF2 salt/verifier, iteration count.
 */
class ProfileStore(context: Context) {
  private val dir = File(context.applicationContext.filesDir, "profiles").apply { mkdirs() }

  fun list(): List<ProfileRecord> =
    dir.listFiles { f -> f.isFile && f.name.endsWith(".meta.json") }
      .orEmpty()
      .mapNotNull { runCatching { readMeta(it) }.getOrNull() }
      .sortedByDescending { it.createdAtEpochMs }

  fun save(
    name: String,
    circuitJson: String,
    password: String,
    existingId: String? = null,
  ): ProfileRecord {
    val id = existingId ?: UUID.randomUUID().toString()
    val salt: ByteArray
    val verifier: ByteArray
    if (password.isEmpty()) {
      salt = ByteArray(0)
      verifier = ByteArray(0)
    } else {
      salt = Pbkdf2.newSalt()
      verifier = Pbkdf2.derive(password, salt)
    }
    val record =
      ProfileRecord(
        id = id,
        name = name.trim().ifBlank { "Untitled" },
        hasPassword = password.isNotEmpty(),
        createdAtEpochMs = System.currentTimeMillis(),
      )
    circuitFile(id).writeText(circuitJson)
    metaFile(id).writeText(metaJson(record, salt, verifier, Pbkdf2.ITERATIONS))
    return record
  }

  fun unlock(id: String, password: String): String {
    val meta = JSONObject(metaFile(id).readText())
    val saltHex = meta.optString("saltHex")
    val verifierHex = meta.optString("verifierHex")
    val iterations = meta.optInt("iterations", Pbkdf2.ITERATIONS)
    if (saltHex.isNotEmpty() && verifierHex.isNotEmpty()) {
      val ok = Pbkdf2.matches(password, Pbkdf2.fromHex(saltHex), Pbkdf2.fromHex(verifierHex), iterations)
      if (!ok) throw IllegalArgumentException("Wrong password")
    }
    return circuitFile(id).readText()
  }

  fun delete(id: String) {
    circuitFile(id).delete()
    metaFile(id).delete()
  }

  private fun circuitFile(id: String) = File(dir, "$id.json")

  private fun metaFile(id: String) = File(dir, "$id.meta.json")

  private fun readMeta(file: File): ProfileRecord {
    val o = JSONObject(file.readText())
    return ProfileRecord(
      id = o.getString("id"),
      name = o.optString("name", "Untitled"),
      hasPassword = o.optString("saltHex").isNotEmpty(),
      createdAtEpochMs = o.optLong("createdAt", file.lastModified()),
    )
  }

  private fun metaJson(record: ProfileRecord, salt: ByteArray, verifier: ByteArray, iterations: Int): String =
    JSONObject()
      .put("id", record.id)
      .put("name", record.name)
      .put("createdAt", record.createdAtEpochMs)
      .put("algorithm", Pbkdf2.ALGORITHM)
      .put("iterations", iterations)
      .put("saltHex", if (salt.isEmpty()) "" else Pbkdf2.toHex(salt))
      .put("verifierHex", if (verifier.isEmpty()) "" else Pbkdf2.toHex(verifier))
      .toString()
}
