package dev.meharali.qforge.ui.circuit

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ExperimentalLayoutApi
import androidx.compose.foundation.layout.FlowRow
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.material3.FilterChip
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Slider
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp

@OptIn(ExperimentalLayoutApi::class)
@Composable
fun GatePalette(vm: CircuitViewModel, modifier: Modifier = Modifier) {
  val selected = vm.catalog.firstOrNull { it.kind == vm.selectedKind }
  Column(modifier.fillMaxWidth()) {
    FlowRow(
      horizontalArrangement = Arrangement.spacedBy(6.dp),
      verticalArrangement = Arrangement.spacedBy(4.dp),
    ) {
      vm.catalog.forEach { gate ->
        FilterChip(
          selected = !vm.eraser && vm.selectedKind == gate.kind,
          onClick = { vm.selectGate(gate.kind) },
          label = { Text(gate.kind, style = MaterialTheme.typography.labelMedium) },
          border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline),
        )
      }
      FilterChip(
        selected = vm.eraser,
        onClick = { vm.selectEraser() },
        label = { Text("Erase", style = MaterialTheme.typography.labelMedium) },
        border = BorderStroke(1.dp, MaterialTheme.colorScheme.outline),
      )
    }
    if (selected?.parametric == true && !vm.eraser) {
      Text(
        "Angle ${"%.3f".format(vm.rotationParam)} rad",
        style = MaterialTheme.typography.labelSmall,
        modifier = Modifier.padding(top = 8.dp),
      )
      Slider(
        value = vm.rotationParam.toFloat(),
        onValueChange = { vm.rotationParam = it.toDouble() },
        valueRange = 0f..(Math.PI * 2).toFloat(),
      )
    }
    Text(
      vm.pendingHint,
      style = MaterialTheme.typography.bodySmall,
      color = MaterialTheme.colorScheme.onSurface.copy(alpha = 0.65f),
      modifier = Modifier.padding(top = 4.dp),
    )
  }
}
