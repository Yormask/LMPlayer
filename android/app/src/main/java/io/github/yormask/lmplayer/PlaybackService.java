package io.github.yormask.lmplayer;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;

/**
 * Keeps LMPlayer alive while music plays in the background (a foreground service), and shows the notification
 * with previous / play-pause / next. While paused the notification stays but can be swiped away.
 */
public class PlaybackService extends Service {
    private static final String CHANNEL = "playback";
    private static final int ID = 1;
    private static final String P = "io.github.yormask.lmplayer.";
    private static final String ACT_SHOW = P + "SHOW", ACT_PREV = P + "PREV", ACT_TOGGLE = P + "TOGGLE", ACT_NEXT = P + "NEXT", ACT_DISMISS = P + "DISMISS";

    private static PlaybackService running;
    private boolean started, stopWhenStarted, foreground;
    private PowerManager.WakeLock wake;

    /** Playing: start the service, or bring the running one up to date. */
    static void show(Context c) {
        if (running != null) { running.post(); return; }
        Intent i = new Intent(c, PlaybackService.class).setAction(ACT_SHOW);
        try {
            if (Build.VERSION.SDK_INT >= 26) c.startForegroundService(i); else c.startService(i);
        } catch (Exception e) {
            // not allowed at this moment (the app is in the background); the music plays on regardless
        }
    }

    /** Paused, or another song: update the notification if it is there. */
    static void refresh() {
        if (running != null) running.post();
    }

    /** Nothing to play, or the player is closing. */
    static void hide() {
        if (running == null) return;
        if (running.started) running.stopSelf();
        else running.stopWhenStarted = true; // Android insists on startForeground first
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onCreate() {
        super.onCreate();
        running = this;
        if (Build.VERSION.SDK_INT >= 26) {
            NotificationChannel ch = new NotificationChannel(CHANNEL, "Playback", NotificationManager.IMPORTANCE_LOW);
            ch.setShowBadge(false);
            manager().createNotificationChannel(ch);
        }
        PowerManager pm = (PowerManager) getSystemService(POWER_SERVICE);
        wake = pm.newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "LMPlayer:playback");
        wake.setReferenceCounted(false);
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        started = true;
        String a = intent != null ? intent.getAction() : null;
        if (ACT_DISMISS.equals(a)) { // the notification was swiped away while paused
            if (Playback.state != 1) { stopSelf(); return START_NOT_STICKY; }
        } else if (ACT_PREV.equals(a)) {
            LMPlayerActivity.nativeCommand(LMPlayerActivity.CMD_PREV, 0);
        } else if (ACT_TOGGLE.equals(a)) {
            LMPlayerActivity.nativeCommand(LMPlayerActivity.CMD_PLAYPAUSE, 0);
        } else if (ACT_NEXT.equals(a)) {
            LMPlayerActivity.nativeCommand(LMPlayerActivity.CMD_NEXT, 0);
        }
        // started with startForegroundService: startForeground has to follow right away, whatever the state
        enterForeground(build());
        if (Playback.state != 1) leaveForeground();
        if (stopWhenStarted) stopSelf();
        return START_NOT_STICKY;
    }

    @Override
    public void onTaskRemoved(Intent rootIntent) {
        stopSelf(); // swiped away from the recent apps: LMPlayer closes
    }

    @Override
    public void onDestroy() {
        if (wake != null && wake.isHeld()) wake.release();
        if (Build.VERSION.SDK_INT >= 24) stopForeground(STOP_FOREGROUND_REMOVE); else stopForeground(true);
        manager().cancel(ID);
        if (running == this) running = null;
        super.onDestroy();
    }

    private NotificationManager manager() {
        return (NotificationManager) getSystemService(NOTIFICATION_SERVICE);
    }

    private void post() {
        Notification n = build();
        if (Playback.state == 1) enterForeground(n);
        else { leaveForeground(); manager().notify(ID, n); }
    }

    private void enterForeground(Notification n) {
        try {
            if (Build.VERSION.SDK_INT >= 29) startForeground(ID, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_MEDIA_PLAYBACK);
            else startForeground(ID, n);
            foreground = true;
        } catch (Exception e) {
            manager().notify(ID, n);
        }
        if (Playback.state == 1 && !wake.isHeld()) wake.acquire(); // the next song has to start with the screen off
    }

    private void leaveForeground() {
        if (foreground) {
            if (Build.VERSION.SDK_INT >= 24) stopForeground(STOP_FOREGROUND_DETACH); else stopForeground(false);
            foreground = false;
        }
        if (wake.isHeld()) wake.release();
    }

    @SuppressWarnings("deprecation")
    private Notification build() {
        boolean playing = Playback.state == 1;
        Notification.Builder b = Build.VERSION.SDK_INT >= 26 ? new Notification.Builder(this, CHANNEL) : new Notification.Builder(this);
        b.setSmallIcon(R.drawable.ic_stat_lmplayer)
                .setContentTitle(Playback.title.length() > 0 ? Playback.title : "LMPlayer")
                .setContentText(Playback.artist)
                .setContentIntent(PendingIntent.getActivity(this, 0, new Intent(this, LMPlayerActivity.class), Playback.pendingFlags()))
                .setDeleteIntent(PendingIntent.getService(this, 4, new Intent(this, PlaybackService.class).setAction(ACT_DISMISS), Playback.pendingFlags()))
                .setVisibility(Notification.VISIBILITY_PUBLIC)
                .setShowWhen(false)
                .setOngoing(playing)
                .addAction(action(android.R.drawable.ic_media_previous, "Previous", ACT_PREV, 1))
                .addAction(action(playing ? android.R.drawable.ic_media_pause : android.R.drawable.ic_media_play, playing ? "Pause" : "Play", ACT_TOGGLE, 2))
                .addAction(action(android.R.drawable.ic_media_next, "Next", ACT_NEXT, 3));
        Notification.MediaStyle style = new Notification.MediaStyle().setShowActionsInCompactView(0, 1, 2);
        if (Playback.session != null) style.setMediaSession(Playback.session.getSessionToken());
        b.setStyle(style);
        if (Build.VERSION.SDK_INT < 26) b.setPriority(Notification.PRIORITY_LOW);
        return b.build();
    }

    @SuppressWarnings("deprecation")
    private Notification.Action action(int icon, String label, String act, int code) {
        Intent i = new Intent(this, PlaybackService.class).setAction(act);
        PendingIntent pi = Build.VERSION.SDK_INT >= 26
                ? PendingIntent.getForegroundService(this, code, i, Playback.pendingFlags())
                : PendingIntent.getService(this, code, i, Playback.pendingFlags());
        return new Notification.Action.Builder(icon, label, pi).build();
    }
}
