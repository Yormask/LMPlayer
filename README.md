# LMPlayer 1.3.1 (Linux)

A tiny skinnable music player in the style of the 2000s desktop jukeboxes. It's one
22 MB program (all 49 skins are inside it) that uses about 15–30 MB of RAM: no browser, no Electron.

![LMPlayer on the desktop with the Red Neon skin: player, equalizer, play list and music library](screenshots/desktop.png)

On a phone (the Android version is on the `android` branch): Blue Neon, Car Stereo Red and Retro Classic.

![LMPlayer on an Android phone in three skins: the play list, the library, and the menu you get by long-pressing a song](screenshots/android.png)

## Run it

    ./lmplayer

or install it into your app menu (no sudo needed):

    sh install.sh

(If you downloaded the files from GitHub instead of the release archive, run `chmod +x lmplayer` before `./lmplayer`.)

It runs on any 64-bit Linux desktop from roughly 2018 on (glibc 2.27+), on X11 or Wayland.
Sound goes through PulseAudio or PipeWire, or ALSA if neither is running.

## Your music library

* Press **ADD** in the Music Library window (or Ctrl+L) and pick your music folder.
  If `~/Music` exists, it is used automatically the first time.
* The player only **reads** your files. It never moves, renames or edits them.
* The folder is remembered, and on each start the library refreshes in the background.
* Search with **Ctrl+F** (or click the search box). Click the column names to sort.
* **Folders ▾** browses one subfolder at a time.
* Supported formats: MP3, FLAC, OGG Vorbis and WAV. M4A/AAC and Opus aren't supported by this lightweight decoder.

## Playlists

* **+ New playlist** in the library sidebar, or select songs and press **MISC → New playlist from selection**.
  Type the name and press Enter.
* Add songs by dragging them onto a playlist's name, or with **MISC → Add selected to playlist**.
* Inside a playlist, drag songs to reorder them, press **REM** (or Delete) to remove them, and use **MISC** to rename or delete the playlist.
* The Playlist window is the play queue. **LIST → Save as playlist** keeps it.
* Playlists are standard `.m3u8` files in `~/.config/lmplayer/playlists/`. They only point at
  your songs, so VLC, Audacious and other players can open them too.

## Skins

49 original skins are built into the program, grouped in the skin menu:

* **2000s classics** (33): Retro Classic, Candy Blueberry, Tangerine, Lime, Grape and Strawberry, Digital Rain,
  Homepage 2000, Classic Gray, Y2K Chrome, Aqua Gel, Luna Blue, Olive and Silver, Neon Trance, Mono LCD, Hi-Fi VFD,
  Brushed Metal, Click Wheel, Royale, Royale Noir, Scene Queen, Web 2.0 Beta, Human Brown, Cross Wave, Gloss Black,
  Aero Glass, Ribbon Blue, Frutiger Sky, Lowercase, and the frosted-glass Aero Sky, Aero Leaf and Aero Blush
* **Modern** (8): Modern Midnight, Snow, Frost and Coral, and Blue Neon, Pink Neon, Green Neon and Red Neon
  (black glass with sweeping light streaks)
* **Car stereo** (4): Car Stereo Blue, Green, Red and Amber: a chrome-and-black faceplate with backlit keys and a
  dot-matrix display that plays an animation while music plays (a night city drive, the ocean, a race and an orbiting
  globe). Click the display, or the **V** on the strip at the left, to switch between the animation, the spectrum,
  the oscilloscope and off.
* **Cyberpunk** (4): Neon City, Night Market, Synth Grid and Red Ronin

Skins you make can have an animation too: add `anim.bmp` (frames of 76×16 pixels side by side, in rows), optionally
`anim@4x.png` for the smooth look and `anim.txt` with `frames=` and `fps=` lines.

A skin can also use PNG sheets instead of BMPs (`volume.png`, `posbar.png`, …). LMPlayer takes the PNG when both are
there, and keeps its see-through parts: that is how the slider knobs show only the knob, with the slider behind it.

* Press **T** (Shift+T backwards), or click the **O** on the little strip at the left of the main window
  (or right-click any title bar) for the skin menu.
* Add more classic `.wsz` skins:
  * double-click the downloaded `.wsz` file (after `sh install.sh`), or drag it onto the player window, or
  * open the skin menu: skins in your Downloads folder (and its subfolders) or on the Desktop are listed under
    **Downloaded, click to use**. **+ Add a skin file…** picks one from anywhere else.
  Installed skins are listed first in the menu, under **Your skins**, and kept in `~/.local/share/lmplayer/skins/`
  (files copied there show up the next time you open the menu).

### Pixel or smooth look

Every skin can be shown two ways. Switch with **P**, or with **Smooth look / Pixel look** at the top of the skin menu.

* **Smooth** (the default): the built-in skins are drawn from high-resolution artwork with sharp text, round
  shapes and smooth gradients at every size (Ctrl + / Ctrl −). Classic `.wsz` skins you add are enlarged with
  an edge-smoothing filter.
* **Pixel**: the original 2000s pixel art, enlarged with hard square pixels.

## Media keys

The keyboard's media keys (play/pause, next, previous, stop), the media functions on Fn + F-key combinations,
headset and Bluetooth headphone buttons, and the desktop's media controls all work, **even when LMPlayer is in
the background or minimized**:

* On GNOME, KDE Plasma, Cinnamon, Budgie and other desktops that route media keys, the player shows up as a
  media player (MPRIS), with the song title in the desktop's media widget. `playerctl play-pause`,
  `playerctl next` etc. work too, so you can bind them to any key you like.
* On window managers that don't handle media keys at all (i3, Openbox, bspwm…), LMPlayer takes the
  media keys itself, but only the ones no other program is using.
  Start it with `--no-key-grab` (or set `grab_media_keys=0` in the settings file) if you'd rather it didn't.
* Volume and mute keys normally control the system volume. When the desktop leaves them free
  and the player window is focused, they change the player's volume instead.

## Keys

| Key | Action |
| --- | --- |
| Z X C V B | Previous, play, pause, stop, next |
| Space | Play / pause |
| ← → | Seek 5 s |
| + − (or mouse wheel on the player) | Volume |
| L | Add files |
| Ctrl+L | Choose music folder |
| Ctrl+F or / | Search the library |
| Enter, Delete, Ctrl+A | Play, remove or select all in the focused list |
| T / Shift+T | Next / previous skin |
| S, R | Shuffle, repeat (off → all → one) |
| P | Smooth / pixel look |
| M | Mini mode (main window only) |
| Ctrl + / Ctrl − | Bigger / smaller (1×–4×) |
| F1 | Key reminder |
| Media keys / Fn combos | Play/pause, next, previous, stop, seek, volume, mute |

On the left strip of the main window: **O** = skins, **A** = always on top, **I** = show/hide the library,
**D** = double size, **V** = visualizer style. Click the time to show remaining time. Drag any title bar to move the window.

## Files it uses

* `~/.config/lmplayer/settings.ini`, `library.tsv` (tag cache), `queue.m3u8`, `playlists/`
* `~/.local/share/lmplayer/skins/` (skins you add)

Command-line options: `lmplayer [files or folders]`, `--look pixel|smooth`, `--skin NAME`, `--scale 1-4`,
`--no-key-grab`, `--version`, `--help`.

File and folder pickers use `zenity` or `kdialog` if one is installed. Without either, you can
type the folder path, or drop folders and files onto the window.

## Uninstall

    sh uninstall.sh

Your settings, playlists and added skins are kept unless you delete them yourself.

## Build from source

See `source/Makefile` (needs a C compiler and SDL2 development files):

    cd source && make && ./lmplayer

The built-in skins are in `source/skins.pack`. `source/tools/` has the scripts that draw them
(Python 3 with Pillow and cairocffi, and the DejaVu and Inter fonts): `gen_hd.py` writes each skin's pixel-art
and high-resolution sheets (`gen_modern.py` and `gen_car.py` draw the Neon, Aero and car-stereo families, `gen_blueneon.py` draws Blue Neon),
`mkpack.py` bundles them.

## Android

The `android` folder builds LMPlayer as an Android app (APK) from the same C code and skins. On a phone the player,
the equalizer and the play list or library stack up on one screen, with touch controls (tap a song to play it,
long-press for its menu). It plays in the background, with notification, lock screen and headset controls.
See `android/README.md` to build it with Android Studio or `./gradlew assembleDebug`.

## What's new in 1.3.1

* New skin: Blue Neon, black with sweeping blue light streaks and glass buttons (in the Modern group).
* The knobs on the sliders (position, volume, balance, equalizer, playlist scroll) no longer sit on a dark or white box
  in the Neon, Aero and car-stereo skins: only the knob is drawn, over the slider.
* Skins can have see-through parts: PNG sheets keep their transparency.

## What's new in 1.3

* 10 new skins: Pink, Green and Red Neon; Aero Sky, Leaf and Blush; and four car-stereo skins with animated displays.
* Skins can include a display animation, shown where the visualizer is.

## What's new in 1.2.5

* Fixed small dots that appeared under the digits 0, 1 and 2 in the small displays (song title, playlist times)
  with the smooth look. They were the accents of Å, Ö and Ä reaching into the digits next to them in the skins' letter art.

## What's new in 1.2.4

* The skin menu no longer has a link to a skins website.

## What's new in 1.2.3

* Double-clicking a `.wsz` skin installs it and switches to it, also while LMPlayer is already open.
* Only one LMPlayer runs at a time: starting it again brings the open one to the front, and a newer version
  replaces an older one that is still open.
* The skin menu shows the version number at the top, and also finds skins in Downloads subfolders, on the
  Desktop, and skins saved as `.zip`.

## What's new in 1.2.2

* Downloaded skins are easy to find: the skin menu lists `.wsz` files in your Downloads folder (click to install),
  has **+ Add a skin file…**, shows your own skins first, rescans the skins folder each time it opens, and has a
  scrollbar when it's longer than the window.
* Menus and messages stay readable with skins whose own colours are low-contrast.

## What's new in 1.2.1

* The small display next to the mini play buttons (bottom right of the Playlist and Music Library windows) was always
  empty and showed up as a blank bar. It now shows the song's time; click it to switch between elapsed and remaining.

## What's new in 1.2

* 15 more 2000s skins, the remaining themes from LMPlayer's first (web) version: Candy Lime, Grape and Strawberry,
  Homepage 2000, Y2K Chrome, Luna Silver, Neon Trance, Click Wheel, Royale, Web 2.0 Beta, Human Brown, Cross Wave,
  Aero Glass, Ribbon Blue and Lowercase. Each has a pixel and a smooth version.
* The skin menu is grouped: 2000s classics, Modern, Cyberpunk, then your own skins.

## What's new in 1.1

* All 23 skins are now inside the program, so it works from any folder without a `skins` directory.
* Smooth look with high-resolution versions of every built-in skin; switch back to the pixel look with **P**.
* Media keys, Fn media combos and headset buttons work in the background (MPRIS), plus `playerctl` support.

Built with SDL2 (zlib license), miniaudio and stb (public domain / MIT). See `LICENSES/`.
