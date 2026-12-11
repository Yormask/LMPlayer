# LMPlayer 1.0 (Linux)

A tiny skinnable music player in the style of the 2000s desktop jukeboxes. It's one
2 MB program that uses about 15–30 MB of RAM: no browser, no Electron.

## Run it

    ./lmplayer

or install it into your app menu (no sudo needed):

    ./install.sh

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

23 original skins are built in: classic 2000s looks (Retro Classic, Luna Blue/Olive, Aqua Gel, Brushed
Metal, Gloss Black, Royale Noir, Candy, Scene Queen, Hi-Fi VFD, Mono LCD…), modern flat ones (Modern Midnight, Snow,
Frost, Coral) and cyberpunk ones (Neon City, Night Market, Synth Grid, Red Ronin).

* Press **T** (Shift+T backwards), or click the **O** on the little strip at the left of the main window.
* Add more: drop any classic `.wsz` skin file onto the player. Thousands of them are archived at
  <https://skins.webamp.org/>. Your skins are kept in `~/.local/share/lmplayer/skins/`.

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
| M | Mini mode (main window only) |
| Ctrl + / Ctrl − | Bigger / smaller (1×–4×) |
| F1 | Key reminder |

On the left strip of the main window: **O** = skins, **A** = always on top, **I** = show/hide the library,
**D** = double size, **V** = visualizer style. Click the time to show remaining time. Drag any title bar to move the window.

## Files it uses

* `~/.config/lmplayer/settings.ini`, `library.tsv` (tag cache), `queue.m3u8`, `playlists/`
* `~/.local/share/lmplayer/skins/`

File and folder pickers use `zenity` or `kdialog` if one is installed. Without either, you can
type the folder path, or drop folders and files onto the window.

## Uninstall

    ./uninstall.sh

## Build from source

See `source/Makefile` (needs a C compiler and SDL2 development files):

    cd source && make && ./lmplayer

Built with SDL2 (zlib license), miniaudio and stb (public domain / MIT). See `LICENSES/`.
