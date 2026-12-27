package dev.meharali.qforge.ui.wizard

import android.content.Context

/** Gemini API key in app-private storage (not the desktop curl path). */
class GeminiKeyStore(context: Context) {
  private val prefs = context.applicationContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)

  fun getKey(): String = prefs.getString(KEY, "").orEmpty()

  fun setKey(key: String) {
    prefs.edit().putString(KEY, key.trim()).apply()
  }

  fun clear() {
    prefs.edit().remove(KEY).apply()
  }

  fun hasKey(): Boolean = getKey().isNotBlank()

  companion object {
    private const val PREFS = "qforge_gemini"
    private const val KEY = "api_key"
  }
}
