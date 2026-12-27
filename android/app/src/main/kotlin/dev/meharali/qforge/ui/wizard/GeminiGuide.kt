package dev.meharali.qforge.ui.wizard

import org.json.JSONArray
import org.json.JSONObject
import java.io.OutputStreamWriter
import java.net.HttpURLConnection
import java.net.URL

/** Optional Gemini walk-through. Uses Android HttpURLConnection, not curl. */
object GeminiGuide {
  private const val ENDPOINT =
    "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.0-flash:generateContent"

  fun explain(apiKey: String, circuitJson: String, stepTitle: String, stepBody: String): String {
    val key = apiKey.trim()
    require(key.isNotEmpty()) { "Set a Gemini API key first." }
    val prompt =
      buildString {
        appendLine("You are QForge, an educational quantum circuit tutor.")
        appendLine("q0 is the top wire and the MSB. Be concise (4–8 sentences).")
        appendLine("Current wizard step: $stepTitle")
        appendLine(stepBody)
        appendLine("Circuit JSON:")
        appendLine(circuitJson.take(4000))
      }
    val body =
      JSONObject()
        .put(
          "contents",
          JSONArray()
            .put(
              JSONObject()
                .put("parts", JSONArray().put(JSONObject().put("text", prompt))),
            ),
        )
        .toString()
    val url = URL("$ENDPOINT?key=${java.net.URLEncoder.encode(key, Charsets.UTF_8.name())}")
    val conn = (url.openConnection() as HttpURLConnection).apply {
      requestMethod = "POST"
      connectTimeout = 20_000
      readTimeout = 30_000
      doOutput = true
      setRequestProperty("Content-Type", "application/json; charset=utf-8")
    }
    try {
      OutputStreamWriter(conn.outputStream, Charsets.UTF_8).use { it.write(body) }
      val stream = if (conn.responseCode in 200..299) conn.inputStream else conn.errorStream
      val text = stream.bufferedReader(Charsets.UTF_8).use { it.readText() }
      if (conn.responseCode !in 200..299) {
        throw IllegalStateException("Gemini HTTP ${conn.responseCode}: ${text.take(400)}")
      }
      return parseText(text)
    } finally {
      conn.disconnect()
    }
  }

  private fun parseText(response: String): String {
    val root = JSONObject(response)
    val candidates = root.optJSONArray("candidates") ?: return response
    val parts =
      candidates.optJSONObject(0)?.optJSONObject("content")?.optJSONArray("parts") ?: return response
    val buf = StringBuilder()
    for (i in 0 until parts.length()) {
      buf.append(parts.getJSONObject(i).optString("text"))
    }
    return buf.toString().ifBlank { response }
  }
}
