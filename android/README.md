# LMPlayer for Android

The same player as the Linux version (the C code in `../source/src`, with all 49 skins) running on a phone, built with SDL2.
On a phone it is one portrait screen: the player, the equalizer, and below them the play list or the music library filling
the rest of the screen.

## Using it

* **Tap a song** to play it. In the library this plays the list you are looking at, starting from that song.
* **Drag** a list to scroll it; flick it and it keeps going.
* **Long-press a song** for the menu (play, remove, add to a playlist, …). While songs are selected, taps select more;
  *Done selecting* or the back button clears the selection.
* **PL** switches between the play list and the library, **EQ** shows or hides the equalizer.
* **Folder…** / **ADD** opens a folder browser: pick the folder your music is in, or add songs to the play list.
* **The top-left button** (or **O** in the clutter bar) is the skin menu. *+ Add a skin file…* opens Android's file
  picker for a `.wsz` you downloaded. You can also open a `.wsz` with LMPlayer from a file manager or share it to LMPlayer.
* **D** in the clutter bar switches between the smooth and the pixel look.
* **Back** closes a menu, then steps back to the play list, then goes to the home screen. The music keeps playing.
* Playing in the background, the notification, the lock screen and headset or Bluetooth buttons all work.
  A call or another app's sound pauses LMPlayer, and so does unplugging the headphones.
* The close button (top right) quits LMPlayer and stops the music.

On the first start Android asks for access to your music (and, on Android 13+, for notifications). LMPlayer reads your
`Music` folder; choose another one with **Folder…**.

## Building the APK

You need the Android SDK and NDK. The easiest way to get them is [Android Studio](https://developer.android.com/studio).

**With Android Studio:** *File → Open* this `android` folder, wait for it to sync (it downloads the build tools, the NDK
and SDL 2.32.10 the first time), then *Build → Build App Bundle(s) / APK(s) → Build APK(s)*. The APK is
`app/build/outputs/apk/debug/app-debug.apk`. Copy it to your phone and open it there to install it
(Android asks you to allow installing apps from that source once).

**From the command line** (with `ANDROID_HOME` or `local.properties` pointing at your SDK):

```
cd android
./gradlew assembleDebug        # app/build/outputs/apk/debug/app-debug.apk
./gradlew installDebug         # straight onto a phone connected with USB debugging
```

`assembleRelease` makes `app-release.apk`. It is signed with your debug key, so it installs the same way. Use a key of
your own before you publish it anywhere.

## How it fits together

* `app/jni/CMakeLists.txt` builds `libSDL2.so` (SDL 2.32.10, downloaded at build time, or put the SDL source in
  `app/jni/SDL`) and `libmain.so` from `../source/src`. `source/src/android.c` takes the place of `mkeys.c`.
* `app/build.gradle` copies `../source/skins.pack` into the APK's assets, uncompressed, so the player reads the skins
  straight from the APK.
* `app/src/main/java/org/libsdl/app` is SDL's own Java code from the same SDL version. Keep the two in step when you update SDL.
* `app/src/main/java/io/github/yormask/lmplayer`:
  * `LMPlayerActivity` handles permissions, the file picker and files opened from other apps.
  * `Playback` handles the media session, audio focus and headphones.
  * `PlaybackService` is the foreground service with the notification.
* The phone layout is in `source/src/main.c`: look for `PHONE`. To try it on Linux: `./lmplayer --phone 1080x2340`.
* The APK carries DejaVu Sans (`app/src/main/assets`, license in `LICENSES/DejaVu-fonts.txt`), so text and symbols
  look the same as on the desktop.
