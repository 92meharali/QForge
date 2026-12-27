package dev.meharali.qforge.ui

import dev.meharali.qforge.ui.about.AboutScreen
import dev.meharali.qforge.ui.about.GateReferenceScreen
import dev.meharali.qforge.ui.about.ThemePreference
import dev.meharali.qforge.ui.profiles.ProfilesScreen
import dev.meharali.qforge.ui.wizard.WizardScreen

/**
 * Menu / settings hooks for Circuit (and later Code / VQE / QAOA).
 *
 * This task does not rewrite [dev.meharali.qforge.MainActivity] or the Circuit editor.
 * Host these composables from an overflow menu or Settings sheet:
 *
 * - Wizard — [WizardScreen] (walk gates; bundled text or gate-catalog fallback; optional Gemini)
 * - Profiles — [ProfilesScreen] (local files, PBKDF2 password check, circuit JSON unencrypted)
 * - About — [AboutScreen] (credits, links, entangled-rings icon, theme toggle)
 * - Gate reference — [GateReferenceScreen]
 * - Theme — [ThemePreference] (`dark` / `light` / `system`)
 *
 * Suggested routes: [WIZARD], [PROFILES], [ABOUT], [GATE_REFERENCE].
 */
object ExtrasEntryPoints {
  const val WIZARD = "wizard"
  const val PROFILES = "profiles"
  const val ABOUT = "about"
  const val GATE_REFERENCE = "gate_reference"

  val menuLabels =
    listOf(
      WIZARD to "Wizard",
      PROFILES to "Profiles",
      ABOUT to "About",
      GATE_REFERENCE to "Gate reference",
    )
}
