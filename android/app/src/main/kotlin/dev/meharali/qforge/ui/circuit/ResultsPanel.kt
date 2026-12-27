package dev.meharali.qforge.ui.circuit

import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.FilterChip
import androidx.compose.material3.LinearProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import dev.meharali.qforge.ui.theme.phaseHue
import kotlin.math.roundToInt

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun ResultsPanel(vm: CircuitViewModel, modifier: Modifier = Modifier) {
  Column(modifier.fillMaxWidth()) {
    FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp), verticalArrangement = Arrangement.spacedBy(4.dp)) {
      ResultsTab.entries.forEach { tab ->
        FilterChip(
          selected = vm.resultsTab == tab,
          onClick = { vm.resultsTab = tab },
          label = { Text(tab.name, style = MaterialTheme.typography.labelSmall) },
        )
      }
    }
    when (vm.resultsTab) {
      ResultsTab.Chances -> ChancesList(vm)
      ResultsTab.Phases -> PhaseList(vm)
      ResultsTab.Bloch -> BlochList(vm)
      ResultsTab.Sample -> SampleList(vm)
      ResultsTab.Sweep -> SweepList(vm)
    }
  }
}

@Composable
private fun ChancesList(vm: CircuitViewModel) {
  val rows = vm.displayedAmplitudes()
  val pin = vm.pinnedIndex
  if (pin != null) {
    val pinned = rows.firstOrNull { it.index == pin }
    Text(
      "Pinned ${pinned?.label ?: "|$pin>"}  ${pct(pinned?.probability ?: 0.0)}",
      style = MaterialTheme.typography.titleSmall,
      modifier = Modifier.padding(vertical = 6.dp),
    )
  }
  LazyColumn(modifier = Modifier.height(180.dp)) {
    items(rows, key = { it.index }) { amp ->
      Row(
        Modifier
          .fillMaxWidth()
          .clickable { vm.pinnedIndex = if (vm.pinnedIndex == amp.index) null else amp.index }
          .padding(vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
      ) {
        Text(amp.label, modifier = Modifier.width(72.dp), style = MaterialTheme.typography.bodySmall)
        LinearProgressIndicator(
          progress = { amp.probability.toFloat().coerceIn(0f, 1f) },
          modifier = Modifier.weight(1f).height(8.dp),
          color = MaterialTheme.colorScheme.onSurface,
          trackColor = MaterialTheme.colorScheme.surfaceVariant,
        )
        Text(pct(amp.probability), modifier = Modifier.padding(start = 8.dp), style = MaterialTheme.typography.bodySmall)
      }
    }
  }
}

@Composable
private fun PhaseList(vm: CircuitViewModel) {
  LazyColumn(modifier = Modifier.height(180.dp)) {
    items(vm.displayedAmplitudes(), key = { it.index }) { amp ->
      Row(
        Modifier.fillMaxWidth().padding(vertical = 4.dp),
        verticalAlignment = Alignment.CenterVertically,
      ) {
        Box(
          Modifier
            .size(12.dp)
            .background(phaseHue(amp.phase))
            .border(1.dp, MaterialTheme.colorScheme.outline),
        )
        Text(
          "${amp.label}  ${"%.3f".format(amp.phase)} rad",
          style = MaterialTheme.typography.bodySmall,
          modifier = Modifier.padding(start = 8.dp),
        )
      }
    }
  }
}

@Composable
private fun BlochList(vm: CircuitViewModel) {
  Column(verticalArrangement = Arrangement.spacedBy(8.dp), modifier = Modifier.padding(top = 8.dp)) {
    vm.displayedBloch().forEachIndexed { q, view ->
      Row(verticalAlignment = Alignment.CenterVertically) {
        BlochSphere(view)
        Column(Modifier.padding(start = 10.dp)) {
          Text("q$q  z=${"%+.2f".format(view.blochZ)}", style = MaterialTheme.typography.labelMedium)
          Text("|0> ${pct(view.probZero)}   |1> ${pct(view.probOne)}", style = MaterialTheme.typography.bodySmall)
        }
      }
    }
  }
}

@Composable
private fun SampleList(vm: CircuitViewModel) {
  if (vm.shots.isEmpty()) {
    Text("Tap Sample in controls to histogram shots.", style = MaterialTheme.typography.bodySmall)
    return
  }
  val total = vm.shots.sumOf { it.count }.coerceAtLeast(1)
  LazyColumn(modifier = Modifier.height(180.dp)) {
    items(vm.shots, key = { it.index }) { bin ->
      val p = bin.count.toDouble() / total
      Row(Modifier.fillMaxWidth().padding(vertical = 4.dp), verticalAlignment = Alignment.CenterVertically) {
        Text(bin.label, modifier = Modifier.width(72.dp), style = MaterialTheme.typography.bodySmall)
        LinearProgressIndicator(
          progress = { p.toFloat() },
          modifier = Modifier.weight(1f).height(8.dp),
          color = MaterialTheme.colorScheme.onSurface,
          trackColor = MaterialTheme.colorScheme.surfaceVariant,
        )
        Text("${bin.count}", modifier = Modifier.padding(start = 8.dp), style = MaterialTheme.typography.bodySmall)
      }
    }
  }
}

@Composable
private fun SweepList(vm: CircuitViewModel) {
  if (vm.sweep.isEmpty()) {
    Text("Open Angle sweep, pick a parametric gate, then run.", style = MaterialTheme.typography.bodySmall)
    return
  }
  LazyColumn(modifier = Modifier.height(180.dp)) {
    items(vm.sweep.size) { i ->
      val pt = vm.sweep[i]
      val top = pt.probabilities.maxByOrNull { it.probability }
      Text(
        "θ=${"%.3f".format(pt.angle)}  ${top?.label ?: ""} ${pct(top?.probability ?: 0.0)}",
        style = MaterialTheme.typography.bodySmall,
      )
    }
  }
}

private fun pct(p: Double) = "${(p * 1000).roundToInt() / 10.0}%"
