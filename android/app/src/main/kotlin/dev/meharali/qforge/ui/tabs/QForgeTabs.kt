package dev.meharali.qforge.ui.tabs

import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import dev.meharali.qforge.QForgeSession
import dev.meharali.qforge.ui.code.CodeScreen
import dev.meharali.qforge.ui.qaoa.QaoaScreen
import dev.meharali.qforge.ui.vqe.VqeScreen

/**
 * Hook for the phone bottom bar: Circuit | Code | VQE | QAOA.
 *
 * Do not rewrite [dev.meharali.qforge.MainActivity] or the Circuit editor from this
 * task. When the Circuit UI owns composition, attach these destinations:
 *
 * ```
 * when (tab) {
 *   QForgeTab.Circuit -> CircuitScreen(session)
 *   QForgeTab.Code -> CodeScreen(session)
 *   QForgeTab.Vqe -> VqeScreen(session)
 *   QForgeTab.Qaoa -> QaoaScreen(session)
 * }
 * ```
 *
 * Or call [QForgeLabPane] for Code / VQE / QAOA only.
 */
enum class QForgeTab(val label: String) {
  Circuit("Circuit"),
  Code("Code"),
  Vqe("VQE"),
  Qaoa("QAOA"),
}

@Composable
fun QForgeLabPane(tab: QForgeTab, session: QForgeSession, modifier: Modifier = Modifier) {
  when (tab) {
    QForgeTab.Circuit -> {
      /* Circuit editor is a sibling task — leave MainActivity / Circuit owner in charge. */
    }
    QForgeTab.Code -> CodeScreen(session, modifier)
    QForgeTab.Vqe -> VqeScreen(session, modifier)
    QForgeTab.Qaoa -> QaoaScreen(session, modifier)
  }
}
