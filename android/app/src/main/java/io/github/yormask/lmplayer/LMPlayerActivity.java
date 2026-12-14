package io.github.yormask.lmplayer;

import android.content.Intent;
import android.content.pm.PackageManager;
import android.database.Cursor;
import android.media.AudioManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Parcelable;
import android.provider.OpenableColumns;
import android.widget.Toast;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.Charset;
import java.util.ArrayList;
import java.util.Locale;

/**
 * LMPlayer's window. SDL runs the player (the C code in source/src) on its own thread; this class adds what
 * only Java can do on Android: permissions, the system file picker, files opened from other apps, and the
 * media notification and lock screen controls (see Playback and PlaybackService).
 */
public class LMPlayerActivity extends SDLActivity {
    /* the same numbers as MK_* in source/src/rp.h */
    static final int CMD_PLAYPAUSE = 1, CMD_PLAY = 2, CMD_PAUSE = 3, CMD_STOP = 4, CMD_NEXT = 5, CMD_PREV = 6, CMD_SEEK_ABS = 8, CMD_RESCAN = 17;
    private static final int REQ_PERMISSIONS = 7101, REQ_SKIN = 7102;

    /** A command for the player (from the notification, the lock screen, a headset, audio focus). Thread-safe. */
    public static native void nativeCommand(int cmd, double arg);
    /** A file for the player: a skin is installed and switched to, music is added to the play list. */
    public static native void nativeOpenFile(String path);

    @Override
    protected String[] getLibraries() {
        return new String[] { "SDL2", "main" };
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        // SDL would hand "open with" data to the C side as a plain path, which content:// links are not:
        // take the intent away from SDL and copy the file in ourselves.
        Intent opened = null, in = getIntent();
        if (isOpenIntent(in)) { opened = in; setIntent(new Intent(Intent.ACTION_MAIN)); }
        super.onCreate(savedInstanceState);
        if (mBrokenLibraries) return;
        setVolumeControlStream(AudioManager.STREAM_MUSIC);
        Playback.init(this);
        askPermissions();
        if (opened != null) openFromIntent(opened);
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        if (isOpenIntent(intent)) openFromIntent(intent);
    }

    @Override
    protected void onDestroy() {
        Playback.release();
        super.onDestroy();
    }

    /* ---------- storage and notification permissions ---------- */
    private void askPermissions() {
        if (Build.VERSION.SDK_INT < 23) return;
        ArrayList<String> want = new ArrayList<String>();
        String media = Build.VERSION.SDK_INT >= 33 ? "android.permission.READ_MEDIA_AUDIO" : "android.permission.READ_EXTERNAL_STORAGE";
        if (checkSelfPermission(media) != PackageManager.PERMISSION_GRANTED) want.add(media);
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED)
            want.add("android.permission.POST_NOTIFICATIONS");
        if (!want.isEmpty()) requestPermissions(want.toArray(new String[0]), REQ_PERMISSIONS);
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        if (requestCode != REQ_PERMISSIONS) { super.onRequestPermissionsResult(requestCode, permissions, grantResults); return; }
        for (int i = 0; i < permissions.length && i < grantResults.length; i++) {
            if (grantResults[i] == PackageManager.PERMISSION_GRANTED && !permissions[i].endsWith("POST_NOTIFICATIONS")) {
                nativeCommand(CMD_RESCAN, 0); // the music folder can be read now
                break;
            }
        }
    }

    /* ---------- called from C (the SDL thread) ---------- */

    /** "+ Add a skin file…" in the skin menu: the system file picker. */
    public void lmPickSkin() {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Intent i = new Intent(Intent.ACTION_OPEN_DOCUMENT);
                i.addCategory(Intent.CATEGORY_OPENABLE);
                i.setType("*/*");
                try {
                    startActivityForResult(i, REQ_SKIN);
                } catch (Exception e) {
                    Toast.makeText(LMPlayerActivity.this, "No file picker on this phone", Toast.LENGTH_LONG).show();
                }
            }
        });
    }

    /** The song, play/pause or the position changed. state: 0 stopped, 1 playing, 2 paused, -1 the player is closing. */
    public void lmNowPlaying(byte[] title, byte[] artist, byte[] album, long durationMs, long positionMs, int state) {
        Playback.update(utf8(title), utf8(artist), utf8(album), durationMs, positionMs, state);
    }

    private static String utf8(byte[] b) {
        return b == null ? "" : new String(b, Charset.forName("UTF-8"));
    }

    /* ---------- files from other apps and from the picker ---------- */
    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode == REQ_SKIN && resultCode == RESULT_OK && data != null && data.getData() != null) copyIn(data.getData());
    }

    private static boolean isOpenIntent(Intent i) {
        return i != null && (Intent.ACTION_VIEW.equals(i.getAction()) || Intent.ACTION_SEND.equals(i.getAction()));
    }

    private void openFromIntent(Intent in) {
        Uri uri = null;
        if (Intent.ACTION_SEND.equals(in.getAction())) {
            Parcelable p = in.getParcelableExtra(Intent.EXTRA_STREAM);
            if (p instanceof Uri) uri = (Uri) p;
        } else {
            uri = in.getData();
        }
        if (uri == null) return;
        if ("file".equals(uri.getScheme()) && uri.getPath() != null) { nativeOpenFile(uri.getPath()); return; }
        copyIn(uri);
    }

    /** Copies what another app gave us into our cache and hands it to the player, which keeps skins in its own folder. */
    private void copyIn(Uri uri) {
        String name = displayName(uri), low = name.toLowerCase(Locale.ROOT), mime = null;
        try { mime = getContentResolver().getType(uri); } catch (Exception e) { /* unknown type */ }
        boolean audio = (mime != null && mime.startsWith("audio/")) || low.endsWith(".mp3") || low.endsWith(".flac") || low.endsWith(".ogg") || low.endsWith(".oga") || low.endsWith(".wav");
        if (!audio && !low.endsWith(".wsz") && !low.endsWith(".zip")) name = name + ".wsz"; // most likely a skin with its name lost on the way
        File dir = new File(getCacheDir(), "opened");
        dir.mkdirs();
        File out = new File(dir, name);
        InputStream is = null;
        OutputStream os = null;
        boolean ok = false;
        try {
            is = getContentResolver().openInputStream(uri);
            if (is != null) {
                os = new FileOutputStream(out);
                byte[] buf = new byte[65536];
                int n;
                while ((n = is.read(buf)) > 0) os.write(buf, 0, n);
                ok = true;
            }
        } catch (Exception e) {
            ok = false;
        } finally {
            try { if (is != null) is.close(); } catch (Exception e) { /* closing anyway */ }
            try { if (os != null) os.close(); } catch (Exception e) { ok = false; }
        }
        if (ok) nativeOpenFile(out.getAbsolutePath());
        else Toast.makeText(this, "Couldn't read that file", Toast.LENGTH_LONG).show();
    }

    private String displayName(Uri uri) {
        String name = null;
        if ("content".equals(uri.getScheme())) {
            Cursor c = null;
            try {
                c = getContentResolver().query(uri, new String[] { OpenableColumns.DISPLAY_NAME }, null, null, null);
                if (c != null && c.moveToFirst()) name = c.getString(0);
            } catch (Exception e) {
                name = null;
            } finally {
                if (c != null) c.close();
            }
        }
        if (name == null) name = uri.getLastPathSegment();
        if (name == null || name.length() == 0) name = "opened";
        return name.replace('/', '_').replace('\\', '_').replace(':', '_');
    }
}
