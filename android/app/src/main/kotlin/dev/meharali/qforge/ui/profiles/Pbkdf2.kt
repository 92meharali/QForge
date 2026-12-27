package dev.meharali.qforge.ui.profiles

import java.security.MessageDigest
import java.security.SecureRandom
import javax.crypto.SecretKeyFactory
import javax.crypto.spec.PBEKeySpec

/**
 * Password verifier matching desktop `ui/profiles.cpp`:
 * PBKDF2-HMAC-SHA256, 100_000 iterations, 16-byte salt, 32-byte key.
 * Circuit JSON files stay plaintext; only this hash is stored.
 */
object Pbkdf2 {
  const val ITERATIONS = 100_000
  const val SALT_BYTES = 16
  const val KEY_BYTES = 32
  const val ALGORITHM = "PBKDF2WithHmacSHA256"

  fun newSalt(): ByteArray {
    val salt = ByteArray(SALT_BYTES)
    SecureRandom().nextBytes(salt)
    return salt
  }

  fun derive(password: String, salt: ByteArray, iterations: Int = ITERATIONS): ByteArray {
    val spec = PBEKeySpec(password.toCharArray(), salt, iterations, KEY_BYTES * 8)
    return try {
      SecretKeyFactory.getInstance(ALGORITHM).generateSecret(spec).encoded
    } finally {
      spec.clearPassword()
    }
  }

  fun matches(password: String, salt: ByteArray, verifier: ByteArray, iterations: Int = ITERATIONS): Boolean {
    val derived = derive(password, salt, iterations)
    return MessageDigest.isEqual(derived, verifier)
  }

  fun toHex(bytes: ByteArray): String = bytes.joinToString("") { "%02x".format(it) }

  fun fromHex(hex: String): ByteArray {
    val clean = hex.trim()
    require(clean.length % 2 == 0) { "hex length must be even" }
    return ByteArray(clean.length / 2) { i ->
      clean.substring(i * 2, i * 2 + 2).toInt(16).toByte()
    }
  }
}
