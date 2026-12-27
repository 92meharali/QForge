package dev.meharali.qforge.ui.code

import android.content.Context
import com.chaquo.python.Python
import com.chaquo.python.android.AndroidPlatform

object PythonRuntime {
  fun ensureStarted(context: Context) {
    if (!Python.isStarted()) {
      Python.start(AndroidPlatform(context.applicationContext))
    }
  }
}
