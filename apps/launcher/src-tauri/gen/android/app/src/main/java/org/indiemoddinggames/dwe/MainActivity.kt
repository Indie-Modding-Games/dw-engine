package org.indiemoddinggames.dwe

import android.content.Intent
import android.os.Bundle
import android.system.Os
import android.view.View
import androidx.activity.enableEdgeToEdge
import androidx.core.view.ViewCompat
import androidx.core.view.WindowInsetsCompat
import java.io.File

class MainActivity : TauriActivity() {
  override fun onCreate(savedInstanceState: Bundle?) {
    // What the launcher's Rust side reads (src/android.rs): the app's folders and whether the game can start.
    Os.setenv("DWE_ANDROID_FILES", filesDir.absolutePath, true)
    Os.setenv("DWE_ANDROID_CACHE", cacheDir.absolutePath, true)
    Os.setenv("DWE_ANDROID_LIBS", applicationInfo.nativeLibraryDir, true)
    Os.setenv("DWE_ANDROID_GAME", if (gameIntent() != null && gameLibraryPresent()) "1" else "0", true)
    enableEdgeToEdge()
    super.onCreate(savedInstanceState)
    // The page draws inside the system bars and the camera cutout, not under them: its pills and sidebar stay reachable.
    val content = findViewById<View>(android.R.id.content)
    ViewCompat.setOnApplyWindowInsetsListener(content) { view, insets ->
      val bars = insets.getInsets(WindowInsetsCompat.Type.systemBars() or WindowInsetsCompat.Type.displayCutout())
      view.setPadding(bars.left, bars.top, bars.right, bars.bottom)
      WindowInsetsCompat.CONSUMED
    }
  }

  private fun gameIntent(): Intent? {
    val intent = Intent(ACTION_PLAY).addCategory(Intent.CATEGORY_DEFAULT).setPackage(packageName)
    return if (packageManager.resolveActivity(intent, 0) != null) intent else null
  }

  // An APK built without the engine (the launcher alone) can still declare PLAY, but has no game to run.
  private fun gameLibraryPresent(): Boolean = File(applicationInfo.nativeLibraryDir, "libdwe-game.so").isFile

  companion object {
    const val ACTION_PLAY = "org.indiemoddinggames.dwe.action.PLAY"
    const val EXTRA_ARGS = "org.indiemoddinggames.dwe.extra.ARGS"
  }
}
