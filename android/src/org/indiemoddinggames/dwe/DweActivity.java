package org.indiemoddinggames.dwe;

import android.content.pm.ActivityInfo;
import android.content.pm.PackageInfo;
import android.content.res.Configuration;
import android.hardware.Sensor;
import android.hardware.SensorEvent;
import android.hardware.SensorEventListener;
import android.hardware.SensorManager;
import android.os.Bundle;
import android.util.Log;
import android.view.WindowInsets;
import android.view.WindowInsetsController;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * The game's activity: SDL's, told which library holds the game. SDL itself is not a library of its own here but part of
 * the game's (it is linked statically, as on the other platforms), so the list holds just that one.
 *
 * The APK carries the team's packs (the game pack and the translations, cooked into .pak archives) as assets, the place
 * a package of the other systems has them beside the program. The game reads files, so before it starts they are copied
 * into the app's files/packs/ folder, where it looks for them (content::teamPacksCandidates). The player's own content
 * is not here: the game reads it from their disc, as everywhere.
 */
public class DweActivity extends SDLActivity {
    private static final String TAG = "dwe";
    private static final String PACKS = "packs";
    private static final String STAMP = ".installed";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // The launcher (another process of this app) never replaces content or packs under a running game: the lock
        // is taken before installPacks, which rewrites files/packs.
        setGameRunning(true);
        try {
            installPacks();
        } catch (IOException | RuntimeException error) {
            // The game starts anyway and says what it misses (its first-run screen), so the cause is found in the log.
            Log.e(TAG, "cannot copy the team's packs: " + error);
        }
        super.onCreate(savedInstanceState);
        // The volume keys always move the media volume (the game's sound), also on the launcher, where nothing plays
        // yet: without this Android moves the ringer's.
        setVolumeControlStream(android.media.AudioManager.STREAM_MUSIC);
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR);
    }

    @Override
    protected void onDestroy() {
        setGameRunning(false);
        super.onDestroy();
        if (isFinishing()) {
            // The game ended (the player quit, or it went back to the launcher): this process has nothing else to do, and
            // a process that stayed cached would start the next game with the engine's statics of this one.
            android.os.Process.killProcess(android.os.Process.myPid());
        }
    }

    /**
     * The lock file the launcher reads to know the game runs (files/game.running holds this process's pid;
     * apps/launcher/src-tauri/src/android_content.rs checks that the pid is still this app's ":game" process, so a lock
     * left by a process the system killed does not count).
     */
    private void setGameRunning(boolean running) {
        final File lock = new File(getFilesDir(), "game.running");
        try {
            if (running) {
                try (FileOutputStream out = new FileOutputStream(lock)) {
                    out.write(Integer.toString(android.os.Process.myPid()).getBytes());
                    out.getFD().sync();
                }
            } else if (!lock.delete() && lock.exists()) {
                Log.w(TAG, "cannot remove " + lock);
            }
        } catch (IOException | RuntimeException error) {
            Log.e(TAG, "cannot write the game's lock file: " + error);
        }
    }

    // A phone (or a foldable folded: its cover screen) plays sideways only, held either way and never upright; a
    // tablet or an unfolded foldable turns freely. SDL asks for its own orientations on every surface change, so the
    // rule is applied to whatever is asked for.
    private boolean isSmallScreen() {
        // The whole display the window is on, not the window: a letterboxed window on a foldable's inner screen
        // reports a small width and would lock itself to landscape for good.
        android.graphics.Rect bounds = getWindowManager().getMaximumWindowMetrics().getBounds();
        float density = getResources().getDisplayMetrics().density;
        return Math.min(bounds.width(), bounds.height()) / density < 600;
    }

    @Override
    public void setRequestedOrientation(int requested) {
        super.setRequestedOrientation(isSmallScreen() ? ActivityInfo.SCREEN_ORIENTATION_SENSOR_LANDSCAPE
                                                      : ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR);
    }

    @Override
    public void onConfigurationChanged(Configuration config) {
        super.onConfigurationChanged(config);
        // Folding or unfolding changes which rule applies.
        setRequestedOrientation(ActivityInfo.SCREEN_ORIENTATION_FULL_SENSOR);
    }

    // Full screen: the status and navigation bars are hidden (a swipe from the edge shows them for a moment), and the
    // game draws under a camera cutout (the theme's layoutInDisplayCutoutMode).
    // The fold's angle in degrees (180 flat, 0 shut), read from the hinge sensor of a foldable; -1 when there is none.
    // The game asks for it (through JNI) to tell the DS posture, half open with the game above and the panel below.
    private volatile float foldAngle = -1.0F;
    private SensorManager sensors;
    private final SensorEventListener hinge = new SensorEventListener() {
        @Override
        public void onSensorChanged(SensorEvent event) {
            foldAngle = event.values[0];
            Log.i(TAG, "hinge angle " + foldAngle);
        }

        @Override
        public void onAccuracyChanged(Sensor sensor, int accuracy) {
        }
    };

    // Shaking the phone charges the battle's finisher (L1/R1 mashing): the accelerometer (gravity removed by a low-pass) says a shake
    // when the acceleration jumps past the threshold.
    private static final float SHAKE_THRESHOLD = 7.0F;
    private static final long SHAKE_GAP_MS = 120L;
    private final float[] gravity = new float[3];
    private volatile long lastShake = 0L;
    private volatile int shakeCount = 0;
    private final SensorEventListener shake = new SensorEventListener() {
        @Override
        public void onSensorChanged(SensorEvent event) {
            float sum = 0.0F;
            for (int i = 0; i < 3; i++) {
                gravity[i] = 0.9F * gravity[i] + 0.1F * event.values[i];
                float linear = event.values[i] - gravity[i];
                sum += linear * linear;
            }
            if (Math.sqrt(sum) > SHAKE_THRESHOLD) {
                long now = android.os.SystemClock.uptimeMillis();
                if (now - lastShake >= SHAKE_GAP_MS) {
                    shakeCount++;
                }
                lastShake = now;
            }
        }

        @Override
        public void onAccuracyChanged(Sensor sensor, int accuracy) {
        }
    };

    // How many shakes there have been since the app started (a jolt at most every SHAKE_GAP_MS counts once).
    public int shakeCount() {
        return shakeCount;
    }

    public float foldAngle() {
        return foldAngle;
    }

    // The battery's charge in percent, plus 1000 while it charges; -1 when it cannot be read. The game draws a small
    // battery icon in the top left corner from it (the sticky battery broadcast needs no receiver of ours).
    public int batteryState() {
        android.content.Intent status = registerReceiver(null,
                new android.content.IntentFilter(android.content.Intent.ACTION_BATTERY_CHANGED));
        if (status == null) {
            return -1;
        }
        int level = status.getIntExtra(android.os.BatteryManager.EXTRA_LEVEL, -1);
        int scale = status.getIntExtra(android.os.BatteryManager.EXTRA_SCALE, 100);
        int plugged = status.getIntExtra(android.os.BatteryManager.EXTRA_PLUGGED, 0);
        if (level < 0 || scale <= 0) {
            return -1;
        }
        return level * 100 / scale + (plugged != 0 ? 1000 : 0);
    }

    // The launcher's disc settings call these (through JNI, android_bridge.cpp) from the game's thread. The copy and share
    // ones answer "" when they worked, else the problem as text.

    /** Copies the file the system's file dialog picked (a content:// address) over a local file. */
    public String copyUriToFile(String uri, String path) {
        try (InputStream in = getContentResolver().openInputStream(android.net.Uri.parse(uri));
                FileOutputStream out = new FileOutputStream(path)) {
            if (in == null) {
                return "cannot open " + uri;
            }
            final byte[] buffer = new byte[1 << 16];
            for (int read = in.read(buffer); read > 0; read = in.read(buffer)) {
                out.write(buffer, 0, read);
            }
            out.getFD().sync();
            return "";
        } catch (IOException | RuntimeException error) {
            Log.e(TAG, "cannot copy " + uri + ": " + error);
            return String.valueOf(error.getMessage());
        }
    }

    /** Copies a local file over the address the save dialog made ("wt": an existing file is cut first). */
    public String copyFileToUri(String path, String uri) {
        try (InputStream in = new java.io.FileInputStream(path);
                OutputStream out = getContentResolver().openOutputStream(android.net.Uri.parse(uri), "wt")) {
            if (out == null) {
                return "cannot open " + uri;
            }
            final byte[] buffer = new byte[1 << 16];
            for (int read = in.read(buffer); read > 0; read = in.read(buffer)) {
                out.write(buffer, 0, read);
            }
            out.flush();
            return "";
        } catch (IOException | RuntimeException error) {
            Log.e(TAG, "cannot write " + uri + ": " + error);
            return String.valueOf(error.getMessage());
        }
    }

    /** The app's own lines of logcat (an app may read its own process's log), the last ones if there are many. */
    public String collectLogcat() {
        final int limit = 1500;
        final java.util.ArrayDeque<String> lines = new java.util.ArrayDeque<>();
        Process process = null;
        try {
            process = new ProcessBuilder("logcat", "-d", "-v", "time", "--pid=" + android.os.Process.myPid())
                    .redirectErrorStream(true).start();
            try (java.io.BufferedReader reader = new java.io.BufferedReader(
                    new java.io.InputStreamReader(process.getInputStream(), java.nio.charset.StandardCharsets.UTF_8))) {
                for (String line = reader.readLine(); line != null; line = reader.readLine()) {
                    lines.addLast(line);
                    if (lines.size() > limit) {
                        lines.removeFirst();
                    }
                }
            }
        } catch (IOException | RuntimeException error) {
            Log.e(TAG, "cannot read logcat: " + error);
        } finally {
            if (process != null) {
                process.destroy();
            }
        }
        return String.join("\n", lines);
    }

    /** The device's model and Android version: no account, serial or name of the owner. */
    public String deviceSummary() {
        return android.os.Build.MANUFACTURER + " " + android.os.Build.MODEL + ", Android "
                + android.os.Build.VERSION.RELEASE + " (API " + android.os.Build.VERSION.SDK_INT + ")";
    }

    /** Opens the system's share sheet with a text (a log is one: a plain text needs no file provider). */
    public String shareText(String subject, String text) {
        try {
            final android.content.Intent send = new android.content.Intent(android.content.Intent.ACTION_SEND);
            send.setType("text/plain");
            send.putExtra(android.content.Intent.EXTRA_SUBJECT, subject);
            send.putExtra(android.content.Intent.EXTRA_TEXT, text);
            final android.content.Intent chooser = android.content.Intent.createChooser(send, subject);
            chooser.addFlags(android.content.Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(chooser);
            return "";
        } catch (RuntimeException error) {
            Log.e(TAG, "cannot share: " + error);
            return String.valueOf(error.getMessage());
        }
    }

    /**
     * Asks the system for a refresh rate (60 or 120 Hz; 0 lets it choose again). It is a preference: a screen without that
     * rate keeps its own. Answers "" when it was asked, else the problem.
     */
    public String setPreferredRefreshRate(String hertz) {
        final float rate;
        try {
            rate = Float.parseFloat(hertz);
        } catch (NumberFormatException error) {
            return "not a rate: " + hertz;
        }
        runOnUiThread(() -> {
            try {
                final android.view.WindowManager.LayoutParams params = getWindow().getAttributes();
                params.preferredRefreshRate = rate;
                getWindow().setAttributes(params);
            } catch (RuntimeException error) {
                Log.e(TAG, "cannot set the refresh rate: " + error);
            }
        });
        return "";
    }

    /**
     * Whether the app may show notifications: "yes" or "no". Below Android 13 they are on unless the player turned them off in the
     * system settings; from 13 (POST_NOTIFICATIONS) they are off until the player allows them in the permission dialog.
     */
    public String notificationsAllowed() {
        try {
            final android.app.NotificationManager manager = getSystemService(android.app.NotificationManager.class);
            return manager != null && manager.areNotificationsEnabled() ? "yes" : "no";
        } catch (RuntimeException error) {
            Log.e(TAG, "cannot read the notification state: " + error);
            return "no";
        }
    }

    /**
     * Goes back to the launcher: RestartActivity (its own process) waits for this one to end and brings the app's launch
     * Activity (the launcher, below the game in the same task) to the front. The game has saved and ends right after
     * this. Answers "" when it was started, else the problem.
     */
    public String restartToLauncher() {
        try {
            final android.content.Intent restart = new android.content.Intent(this, RestartActivity.class);
            restart.putExtra(RestartActivity.EXTRA_PID, android.os.Process.myPid());
            restart.addFlags(android.content.Intent.FLAG_ACTIVITY_NO_ANIMATION);
            startActivity(restart);
            return "";
        } catch (RuntimeException error) {
            Log.e(TAG, "cannot go back to the launcher: " + error);
            return String.valueOf(error.getMessage());
        }
    }

    /** Opens this app's notification page of the system settings (where a permission the dialog will not ask again is given). */
    public String openNotificationSettings() {
        try {
            final android.content.Intent settings = new android.content.Intent(android.provider.Settings.ACTION_APP_NOTIFICATION_SETTINGS);
            settings.putExtra(android.provider.Settings.EXTRA_APP_PACKAGE, getPackageName());
            startActivity(settings);
            return "";
        } catch (RuntimeException error) {
            Log.e(TAG, "cannot open the notification settings: " + error);
            return String.valueOf(error.getMessage());
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        sensors = (SensorManager) getSystemService(SENSOR_SERVICE);
        final Sensor sensor = sensors == null ? null : sensors.getDefaultSensor(Sensor.TYPE_HINGE_ANGLE);
        if (sensor != null) {
            // An on-change sensor may say nothing until the hinge moves: the angle of before the pause stays.
            sensors.registerListener(hinge, sensor, SensorManager.SENSOR_DELAY_UI);
        }
        final Sensor accelerometer = sensors == null ? null : sensors.getDefaultSensor(Sensor.TYPE_ACCELEROMETER);
        if (accelerometer != null) {
            sensors.registerListener(shake, accelerometer, SensorManager.SENSOR_DELAY_GAME);
        }
    }

    @Override
    protected void onPause() {
        if (sensors != null) {
            sensors.unregisterListener(hinge);
            sensors.unregisterListener(shake);
        }
        super.onPause();
    }

    /** A short tick under the finger, called from the game's touch buttons (through JNI) when one is pressed. */
    public void tick() {
        runOnUiThread(() -> getWindow().getDecorView().performHapticFeedback(
            android.view.HapticFeedbackConstants.VIRTUAL_KEY));
    }

    private void hideSystemBars() {
        getWindow().setDecorFitsSystemWindows(false);
        WindowInsetsController controller = getWindow().getInsetsController();
        if (controller != null) {
            controller.hide(WindowInsets.Type.systemBars());
            controller.setSystemBarsBehavior(WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
        }
    }

    @Override
    public void onWindowFocusChanged(boolean hasFocus) {
        super.onWindowFocusChanged(hasFocus);
        if (hasFocus) {
            hideSystemBars();
        }
    }

    @Override
    protected String[] getLibraries() {
        return new String[] {"dwe-game"};
    }

    /**
     * The action another component sends to start the game, and the string array of arguments it may carry (ADR 0027:
     * the launcher of this app uses this contract, so does any other launcher of the same package).
     */
    public static final String ACTION_PLAY = "org.indiemoddinggames.dwe.action.PLAY";
    public static final String EXTRA_ARGS = "org.indiemoddinggames.dwe.extra.ARGS";

    /** The game's command line: what the launcher put in the PLAY intent's ARGS extra (graphics flags, --data...). */
    @Override
    protected String[] getArguments() {
        final String[] args = getIntent() != null ? getIntent().getStringArrayExtra(EXTRA_ARGS) : null;
        return args != null ? args : new String[0];
    }

    /** The game's own main(): SDL looks up SDL_main by default, which a program that includes SDL_main.h defines. */
    @Override
    protected String getMainFunction() {
        return "main";
    }

    /** Copies the packs of the APK into files/packs/ when this install of the APK has not copied them yet. */
    private void installPacks() throws IOException {
        final PackageInfo info;
        try {
            info = getPackageManager().getPackageInfo(getPackageName(), 0);
        } catch (android.content.pm.PackageManager.NameNotFoundException error) {
            throw new IOException(error);
        }
        // Every install or update of the APK changes this, so new packs always replace the old ones.
        final String version = Long.toString(info.lastUpdateTime);
        final File folder = new File(getFilesDir(), PACKS);
        final File stamp = new File(folder, STAMP);
        if (stamp.isFile() && version.equals(readText(stamp))) {
            return;
        }
        final String[] names = getAssets().list(PACKS);
        if (names == null || names.length == 0) {
            return;
        }
        if (!folder.isDirectory() && !folder.mkdirs()) {
            throw new IOException("cannot create " + folder);
        }
        // What an older APK carried and this one does not must not stay where the game looks for packs.
        final java.util.Set<String> wanted = new java.util.HashSet<>(java.util.Arrays.asList(names));
        final String[] present = folder.list();
        if (present != null) {
            for (String name : present) {
                if (!wanted.contains(name) && !name.equals(STAMP)) {
                    new File(folder, name).delete();
                }
            }
        }
        for (String name : names) {
            final File target = new File(folder, name);
            final File partial = new File(folder, name + ".partial");
            try (InputStream in = getAssets().open(PACKS + "/" + name);
                    FileOutputStream out = new FileOutputStream(partial)) {
                final byte[] buffer = new byte[1 << 16];
                for (int read = in.read(buffer); read > 0; read = in.read(buffer)) {
                    out.write(buffer, 0, read);
                }
                // On disk before the rename, so a power cut never leaves an empty pack under a valid stamp.
                out.getFD().sync();
            }
            // Renamed whole, so a stopped copy never leaves half a pack where the game looks for it.
            if (!partial.renameTo(target)) {
                throw new IOException("cannot move " + partial + " to " + target);
            }
        }
        try (FileOutputStream out = new FileOutputStream(stamp)) {
            out.write(version.getBytes());
            out.getFD().sync();
        }
        Log.i(TAG, "copied " + names.length + " packs to " + folder);
    }

    private static String readText(File file) throws IOException {
        try (InputStream in = new java.io.FileInputStream(file)) {
            return new String(in.readAllBytes()).trim();
        }
    }
}
