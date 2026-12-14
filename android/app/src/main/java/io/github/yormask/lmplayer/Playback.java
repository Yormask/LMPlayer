package io.github.yormask.lmplayer;

import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioAttributes;
import android.media.AudioFocusRequest;
import android.media.AudioManager;
import android.media.MediaMetadata;
import android.media.session.MediaSession;
import android.media.session.PlaybackState;
import android.os.Build;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;

/**
 * What Android shows and controls: the media session (lock screen, Bluetooth, headset buttons), audio focus
 * (a call or another app pauses LMPlayer), headphones unplugged, and the playback service with its notification.
 * Everything here runs on the main thread.
 */
final class Playback {
    static Context app;
    static MediaSession session;
    static String title = "", artist = "", album = "";
    static int state; // 0 stopped, 1 playing, 2 paused

    private static Handler ui;
    private static AudioManager audio;
    private static Object focusRequest; // AudioFocusRequest on Android 8+
    private static boolean hasFocus, pausedForFocus;
    private static BroadcastReceiver noisy;

    private Playback() {
    }

    static int pendingFlags() {
        return PendingIntent.FLAG_UPDATE_CURRENT | (Build.VERSION.SDK_INT >= 23 ? PendingIntent.FLAG_IMMUTABLE : 0);
    }

    private static void send(int cmd) {
        LMPlayerActivity.nativeCommand(cmd, 0);
    }

    static void init(Context c) {
        if (session != null) return;
        app = c.getApplicationContext();
        ui = new Handler(Looper.getMainLooper());
        audio = (AudioManager) app.getSystemService(Context.AUDIO_SERVICE);
        session = new MediaSession(app, "LMPlayer");
        session.setCallback(new MediaSession.Callback() {
            @Override public void onPlay() { send(LMPlayerActivity.CMD_PLAY); }
            @Override public void onPause() { send(LMPlayerActivity.CMD_PAUSE); }
            @Override public void onStop() { send(LMPlayerActivity.CMD_PAUSE); }
            @Override public void onSkipToNext() { send(LMPlayerActivity.CMD_NEXT); }
            @Override public void onSkipToPrevious() { send(LMPlayerActivity.CMD_PREV); }
            @Override public void onSeekTo(long pos) { LMPlayerActivity.nativeCommand(LMPlayerActivity.CMD_SEEK_ABS, pos / 1000.0); }
        });
        if (Build.VERSION.SDK_INT < 26) {
            session.setFlags(MediaSession.FLAG_HANDLES_MEDIA_BUTTONS | MediaSession.FLAG_HANDLES_TRANSPORT_CONTROLS);
        }
        session.setSessionActivity(PendingIntent.getActivity(app, 0, new Intent(app, LMPlayerActivity.class), pendingFlags()));
    }

    /** From the player's thread: move over to the main thread. */
    static void update(final String t, final String a, final String al, final long duration, final long position, final int s) {
        Handler h = ui;
        if (h == null) return;
        h.post(new Runnable() {
            @Override
            public void run() {
                apply(t, a, al, duration, position, s);
            }
        });
    }

    private static void apply(String t, String a, String al, long duration, long position, int s) {
        if (session == null) return;
        if (s < 0) { release(); return; } // the player is closing
        title = t; artist = a; album = al; state = s;
        session.setMetadata(new MediaMetadata.Builder()
                .putString(MediaMetadata.METADATA_KEY_TITLE, t)
                .putString(MediaMetadata.METADATA_KEY_ARTIST, a)
                .putString(MediaMetadata.METADATA_KEY_ALBUM, al)
                .putLong(MediaMetadata.METADATA_KEY_DURATION, duration)
                .build());
        long actions = PlaybackState.ACTION_PLAY | PlaybackState.ACTION_PAUSE | PlaybackState.ACTION_PLAY_PAUSE
                | PlaybackState.ACTION_SKIP_TO_NEXT | PlaybackState.ACTION_SKIP_TO_PREVIOUS | PlaybackState.ACTION_STOP | PlaybackState.ACTION_SEEK_TO;
        int ps = s == 1 ? PlaybackState.STATE_PLAYING : s == 2 ? PlaybackState.STATE_PAUSED : PlaybackState.STATE_STOPPED;
        session.setPlaybackState(new PlaybackState.Builder()
                .setActions(actions)
                .setState(ps, position, s == 1 ? 1f : 0f, SystemClock.elapsedRealtime())
                .build());
        boolean loaded = t.length() > 0;
        session.setActive(loaded);
        if (s == 1) { takeFocus(); listenNoisy(true); } else listenNoisy(false);
        if (s == 1) PlaybackService.show(app);   // in the foreground while playing: Android keeps the app alive
        else if (loaded) PlaybackService.refresh(); // paused: the notification stays until swiped away
        else { PlaybackService.hide(); dropFocus(); }
    }

    /** The player is closing. */
    static void release() {
        listenNoisy(false);
        dropFocus();
        PlaybackService.hide();
        state = 0;
        if (session != null) {
            session.setActive(false);
            session.release();
            session = null;
        }
    }

    /* ---------- audio focus: a call or another app's sound pauses us; a short interruption resumes us after ---------- */
    private static final AudioManager.OnAudioFocusChangeListener focusListener = new AudioManager.OnAudioFocusChangeListener() {
        @Override
        public void onAudioFocusChange(int change) {
            if (change == AudioManager.AUDIOFOCUS_LOSS) {
                hasFocus = false; pausedForFocus = false;
                if (state == 1) send(LMPlayerActivity.CMD_PAUSE);
            } else if (change == AudioManager.AUDIOFOCUS_LOSS_TRANSIENT) {
                hasFocus = false;
                if (state == 1) { pausedForFocus = true; send(LMPlayerActivity.CMD_PAUSE); }
            } else if (change == AudioManager.AUDIOFOCUS_GAIN) {
                hasFocus = true;
                if (pausedForFocus) { pausedForFocus = false; send(LMPlayerActivity.CMD_PLAY); }
            }
            // AUDIOFOCUS_LOSS_TRANSIENT_CAN_DUCK: Android lowers our volume by itself
        }
    };

    private static void takeFocus() {
        if (hasFocus || audio == null) return;
        int r;
        if (Build.VERSION.SDK_INT >= 26) {
            if (focusRequest == null) {
                focusRequest = new AudioFocusRequest.Builder(AudioManager.AUDIOFOCUS_GAIN)
                        .setAudioAttributes(new AudioAttributes.Builder()
                                .setUsage(AudioAttributes.USAGE_MEDIA)
                                .setContentType(AudioAttributes.CONTENT_TYPE_MUSIC)
                                .build())
                        .setOnAudioFocusChangeListener(focusListener, ui)
                        .build();
            }
            r = audio.requestAudioFocus((AudioFocusRequest) focusRequest);
        } else {
            r = audio.requestAudioFocus(focusListener, AudioManager.STREAM_MUSIC, AudioManager.AUDIOFOCUS_GAIN);
        }
        hasFocus = r == AudioManager.AUDIOFOCUS_REQUEST_GRANTED;
        if (r == AudioManager.AUDIOFOCUS_REQUEST_FAILED) send(LMPlayerActivity.CMD_PAUSE); // e.g. during a phone call
    }

    private static void dropFocus() {
        if (audio == null) return;
        if (Build.VERSION.SDK_INT >= 26) {
            if (focusRequest != null) audio.abandonAudioFocusRequest((AudioFocusRequest) focusRequest);
        } else {
            audio.abandonAudioFocus(focusListener);
        }
        hasFocus = false; pausedForFocus = false;
    }

    /* ---------- headphones unplugged or Bluetooth gone: pause instead of playing out loud ---------- */
    private static void listenNoisy(boolean on) {
        if (app == null || on == (noisy != null)) return;
        if (on) {
            noisy = new BroadcastReceiver() {
                @Override
                public void onReceive(Context c, Intent i) {
                    if (AudioManager.ACTION_AUDIO_BECOMING_NOISY.equals(i.getAction())) send(LMPlayerActivity.CMD_PAUSE);
                }
            };
            app.registerReceiver(noisy, new IntentFilter(AudioManager.ACTION_AUDIO_BECOMING_NOISY));
        } else {
            try { app.unregisterReceiver(noisy); } catch (Exception e) { /* already gone */ }
            noisy = null;
        }
    }
}
