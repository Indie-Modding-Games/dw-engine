package com.indiemoddinggames.dwe;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.Process;
import android.util.Log;

import java.io.File;

/**
 * Brings the player back to the launcher from a game that is running: DweActivity starts this one in its own process
 * (":restart" in the manifest), the game ends, and this waits for the game's process (":game") to be gone and then brings
 * the app's launch Activity (the launcher, which stayed below the game in the same task) to the front. The game saves
 * before it asks for this. Nothing is drawn: the theme is transparent and the activity lives for a moment.
 */
public class RestartActivity extends Activity {
    private static final String TAG = "dwe";
    public static final String EXTRA_PID = "pid";
    private static final long POLL_MS = 100L;
    private static final long GRACE_MS = 4000L;

    private final Handler handler = new Handler(Looper.getMainLooper());
    private int gamePid;
    private long waited = 0L;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        gamePid = getIntent().getIntExtra(EXTRA_PID, -1);
        handler.post(this::waitForGame);
    }

    private void waitForGame() {
        final boolean alive = gamePid > 0 && new File("/proc/" + gamePid).exists();
        if (alive && waited < GRACE_MS) {
            waited += POLL_MS;
            handler.postDelayed(this::waitForGame, POLL_MS);
            return;
        }
        if (alive) {
            // The game did not end by itself in time (its audio or network threads can hold it): it has saved, so it is stopped.
            Log.w(TAG, "the game's process " + gamePid + " did not end, stopping it");
            Process.killProcess(gamePid);
        }
        final Intent launch = getPackageManager().getLaunchIntentForPackage(getPackageName());
        if (launch != null) {
            // Not CLEAR_TASK: the launcher's process and page are alive and stay as the player left them (singleTask
            // brings the one that exists to the front and drops what is above it).
            launch.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK | Intent.FLAG_ACTIVITY_REORDER_TO_FRONT);
            startActivity(launch);
        }
        finish();
        // This process has nothing else to do.
        Process.killProcess(Process.myPid());
    }
}
