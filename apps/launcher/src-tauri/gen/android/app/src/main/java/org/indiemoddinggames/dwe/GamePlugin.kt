package org.indiemoddinggames.dwe

import android.app.Activity
import android.content.ClipData
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.opengl.EGL14
import android.opengl.GLES20
import android.os.Build
import android.provider.OpenableColumns
import android.util.Log
import androidx.core.content.FileProvider
import app.tauri.annotation.Command
import app.tauri.annotation.InvokeArg
import app.tauri.annotation.TauriPlugin
import app.tauri.plugin.Invoke
import app.tauri.plugin.JSObject
import app.tauri.plugin.Plugin
import java.io.File

@InvokeArg
class PickedArgs {
    lateinit var uri: String
}

@InvokeArg
class ShareArgs {
    lateinit var path: String
    var mime: String = "application/octet-stream"
    var title: String? = null
}

@InvokeArg
class LaunchArgs {
    var args: Array<String> = emptyArray()
}

/**
 * The game is the second Activity of this same app (docs/architecture/android-launcher-bridge.md, ADR 0027): this tells
 * the launcher the app's version and starts the game through the PLAY contract. The Rust side is src/android.rs.
 */
@TauriPlugin
class GamePlugin(private val activity: Activity) : Plugin(activity) {
    @Command
    fun gameInfo(invoke: Invoke) {
        val answer = JSObject()
        try {
            val info = activity.packageManager.getPackageInfo(activity.packageName, 0)
            answer.put("installed", true)
            answer.put("versionName", info.versionName ?: "")
            answer.put("versionCode", info.longVersionCode)
        } catch (_: PackageManager.NameNotFoundException) {
            answer.put("installed", false)
        }
        invoke.resolve(answer)
    }

    @Command
    fun launchGame(invoke: Invoke) {
        try {
            // ADR 0027's contract: the PLAY action of this app, the arguments as a string array. The game's Activity (process
            // ":game") goes on top of the launcher's, in this task.
            val args = invoke.parseArgs(LaunchArgs::class.java).args
            val intent = Intent(MainActivity.ACTION_PLAY).addCategory(Intent.CATEGORY_DEFAULT).setPackage(activity.packageName)
            activity.startActivity(intent.putExtra(MainActivity.EXTRA_ARGS, args))
            invoke.resolve()
        } catch (error: Exception) {
            invoke.reject("cannot open the game: ${error.message}")
        }
    }

    /** The extractor version of this app's dwx (assets/EXTRACTOR_VERSION, written by scripts/android.sh next to the library). */
    @Command
    fun environment(invoke: Invoke) {
        val json = JSObject()
        try {
            val text = activity.assets.open("EXTRACTOR_VERSION").bufferedReader().use { it.readText() }.trim()
            json.put("extractorVersion", text.toInt())
        } catch (_: Exception) {
        }
        invoke.resolve(json)
    }

    /**
     * A read descriptor on the file the player picked with the system's file picker (a content:// URI), with its name and
     * size. The Rust side owns the descriptor from here and closes it; nothing is kept of the URI.
     */
    @Command
    fun pickedOpen(invoke: Invoke) {
        try {
            val args = invoke.parseArgs(PickedArgs::class.java)
            val uri = Uri.parse(args.uri)
            val json = JSObject()
            activity.contentResolver.query(uri, arrayOf(OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE), null, null, null)?.use { cursor ->
                if (cursor.moveToFirst()) {
                    val name = cursor.getColumnIndex(OpenableColumns.DISPLAY_NAME)
                    val size = cursor.getColumnIndex(OpenableColumns.SIZE)
                    if (name >= 0 && !cursor.isNull(name)) json.put("name", cursor.getString(name))
                    if (size >= 0 && !cursor.isNull(size)) json.put("size", cursor.getLong(size))
                }
            }
            val descriptor = activity.contentResolver.openFileDescriptor(uri, "r")
                ?: return invoke.reject("cannot open the picked file")
            json.put("fd", descriptor.detachFd())
            invoke.resolve(json)
        } catch (error: Exception) {
            invoke.reject("${error.javaClass.simpleName}: ${error.message}")
        }
    }

    /**
     * Opens the system's share sheet on a file of the app's cache folder cache/reports/ (the bug report's zip, written by
     * src/reports.rs): a FileProvider URI (authority applicationId.fileprovider, res/xml/file_paths.xml) with a read grant for
     * whatever app the player picks. A file anywhere else is refused, so the page cannot hand out the app's other files.
     */
    @Command
    fun shareFile(invoke: Invoke) {
        try {
            val args = invoke.parseArgs(ShareArgs::class.java)
            val allowed = File(activity.cacheDir, "reports").canonicalFile
            val file = File(args.path).canonicalFile
            if (file.parentFile != allowed || !file.isFile) return invoke.reject("not a file of the share folder")
            val uri = FileProvider.getUriForFile(activity, activity.packageName + ".fileprovider", file)
            val send = Intent(Intent.ACTION_SEND).apply {
                type = args.mime
                putExtra(Intent.EXTRA_STREAM, uri)
                putExtra(Intent.EXTRA_SUBJECT, file.nameWithoutExtension)
                clipData = ClipData.newRawUri(file.name, uri)
                addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
            }
            activity.startActivity(Intent.createChooser(send, args.title))
            invoke.resolve()
        } catch (error: Exception) {
            invoke.reject("${error.javaClass.simpleName}: ${error.message}")
        }
    }

    /** The Vulkan version this phone declares (android.hardware.vulkan.version, encoded major<<22 | minor<<12 | patch); 0 if none. */
    @Command
    fun vulkan(invoke: Invoke) {
        val json = JSObject()
        val declared = activity.packageManager.systemAvailableFeatures?.firstOrNull { it.name == PackageManager.FEATURE_VULKAN_HARDWARE_VERSION }
        json.put("version", declared?.version ?: 0)
        invoke.resolve(json)
    }

    /**
     * The phone's GPU and screen, for the launcher's graphics row and its automatic preset (src/graphics_preset.rs). The GPU's
     * name is what the driver reports for an OpenGL ES context (GL_RENDERER: "Mali-G710", "Adreno (TM) 740"), read from a
     * 1x1 off-screen context the plugin makes and drops at once: it needs no game process, no Vulkan loader and no
     * permission, and Vulkan drivers name the same GPU. The screen is the one this window is on now (a foldable has two).
     */
    @Command
    fun gpuInfo(invoke: Invoke) {
        val json = JSObject()
        val (renderer, vendor, version) = readGlStrings()
        json.put("renderer", renderer)
        json.put("vendor", vendor)
        json.put("glVersion", version)
        json.put("hardware", Build.HARDWARE)
        json.put("model", Build.MODEL)
        val metrics = activity.windowManager.currentWindowMetrics.bounds
        val resources = activity.resources
        val screen = JSObject()
        screen.put("widthPx", metrics.width())
        screen.put("heightPx", metrics.height())
        screen.put("densityDpi", resources.configuration.densityDpi)
        screen.put("smallestWidthDp", resources.configuration.smallestScreenWidthDp)
        screen.put("refreshHz", activity.display?.refreshRate?.toDouble() ?: 60.0)
        screen.put("foldable", activity.packageManager.hasSystemFeature("android.hardware.sensor.hinge_angle"))
        json.put("screen", screen)
        invoke.resolve(json)
    }

    /**
     * Whether the page was opened by the game handing the player back (RestartActivity brings this Activity to the front
     * with FLAG_ACTIVITY_REORDER_TO_FRONT; the home screen's icon never sets it): the automatic start must not send the player
     * straight back into the game they just left.
     */
    @Command
    fun openedByGame(invoke: Invoke) {
        val flags = activity.intent?.flags ?: 0
        Log.i("dwe", "launcher intent flags 0x" + Integer.toHexString(flags))
        val json = JSObject()
        json.put("fromGame", (flags and Intent.FLAG_ACTIVITY_REORDER_TO_FRONT) != 0)
        invoke.resolve(json)
    }

    private fun readGlStrings(): Triple<String, String, String> {
        val none = Triple("", "", "")
        val display = EGL14.eglGetDisplay(EGL14.EGL_DEFAULT_DISPLAY)
        if (display == EGL14.EGL_NO_DISPLAY) return none
        val versions = IntArray(2)
        if (!EGL14.eglInitialize(display, versions, 0, versions, 1)) return none
        var context = EGL14.EGL_NO_CONTEXT
        var surface = EGL14.EGL_NO_SURFACE
        try {
            val wanted = intArrayOf(
                EGL14.EGL_RENDERABLE_TYPE, EGL14.EGL_OPENGL_ES2_BIT,
                EGL14.EGL_SURFACE_TYPE, EGL14.EGL_PBUFFER_BIT,
                EGL14.EGL_NONE,
            )
            val configs = arrayOfNulls<android.opengl.EGLConfig>(1)
            val count = IntArray(1)
            if (!EGL14.eglChooseConfig(display, wanted, 0, configs, 0, 1, count, 0) || count[0] < 1) return none
            context = EGL14.eglCreateContext(display, configs[0], EGL14.EGL_NO_CONTEXT, intArrayOf(EGL14.EGL_CONTEXT_CLIENT_VERSION, 2, EGL14.EGL_NONE), 0)
            surface = EGL14.eglCreatePbufferSurface(display, configs[0], intArrayOf(EGL14.EGL_WIDTH, 1, EGL14.EGL_HEIGHT, 1, EGL14.EGL_NONE), 0)
            if (context == EGL14.EGL_NO_CONTEXT || surface == EGL14.EGL_NO_SURFACE) return none
            if (!EGL14.eglMakeCurrent(display, surface, surface, context)) return none
            return Triple(
                GLES20.glGetString(GLES20.GL_RENDERER) ?: "",
                GLES20.glGetString(GLES20.GL_VENDOR) ?: "",
                GLES20.glGetString(GLES20.GL_VERSION) ?: "",
            )
        } catch (error: Exception) {
            Log.w("dwe", "the GPU could not be read: ${error.message}")
            return none
        } finally {
            EGL14.eglMakeCurrent(display, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_SURFACE, EGL14.EGL_NO_CONTEXT)
            if (surface != EGL14.EGL_NO_SURFACE) EGL14.eglDestroySurface(display, surface)
            if (context != EGL14.EGL_NO_CONTEXT) EGL14.eglDestroyContext(display, context)
            // The display is not terminated: it is the process's own, shared with the WebView.
        }
    }
}
