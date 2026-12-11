#!/bin/sh
# Installs LMPlayer for your user only (no sudo needed).
set -e
D="$(cd "$(dirname "$0")" && pwd)"
BIN="${XDG_BIN_HOME:-$HOME/.local/bin}"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"

# tidy up an earlier install made under the old name
rm -f "$BIN/retroplayer" "$DATA/applications/retroplayer.desktop" "$DATA/icons/hicolor/256x256/apps/retroplayer.png"
if [ -d "$DATA/retroplayer" ] && [ ! -d "$DATA/lmplayer" ]; then mv "$DATA/retroplayer" "$DATA/lmplayer"; fi

mkdir -p "$BIN" "$DATA/lmplayer/skins" "$DATA/applications" "$DATA/icons/hicolor/256x256/apps" "$DATA/mime/packages"
install -m 755 "$D/lmplayer" "$BIN/lmplayer"   # the built-in skins are inside the program
install -m 644 "$D/lmplayer.png" "$DATA/icons/hicolor/256x256/apps/lmplayer.png"

cat > "$DATA/applications/lmplayer.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=LMPlayer
GenericName=Music Player
Comment=Tiny skinnable music player with a music library and playlists
Keywords=music;player;audio;mp3;flac;playlist;skins;
Exec="$BIN/lmplayer" %F
Icon=lmplayer
Terminal=false
Categories=AudioVideo;Audio;Player;
MimeType=audio/mpeg;audio/mp3;audio/flac;audio/x-flac;audio/ogg;audio/x-vorbis+ogg;audio/wav;audio/x-wav;audio/x-mpegurl;interface/x-winamp-skin;
StartupWMClass=lmplayer
EOF

# .wsz skin files: double-click (or Open With) installs the skin in LMPlayer
cat > "$DATA/mime/packages/lmplayer-skin.xml" <<EOF
<?xml version="1.0" encoding="UTF-8"?>
<mime-info xmlns="http://www.freedesktop.org/standards/shared-mime-info">
  <mime-type type="interface/x-winamp-skin">
    <comment>Classic player skin</comment>
    <sub-class-of type="application/zip"/>
    <glob pattern="*.wsz" weight="60"/>
  </mime-type>
</mime-info>
EOF
update-mime-database "$DATA/mime" >/dev/null 2>&1 || true
update-desktop-database "$DATA/applications" >/dev/null 2>&1 || true
xdg-mime default lmplayer.desktop interface/x-winamp-skin >/dev/null 2>&1 || true
gtk-update-icon-cache -q "$DATA/icons/hicolor" >/dev/null 2>&1 || true

echo "Installed LMPlayer $("$BIN/lmplayer" --version 2>/dev/null | cut -d' ' -f2)."
echo "If an older LMPlayer is open, the new one replaces it the next time you start LMPlayer."
echo "Double-click a downloaded .wsz skin to use it."
echo "Open it from your app menu, or run: lmplayer"
case ":$PATH:" in
  *":$BIN:"*) ;;
  *) echo "Note: $BIN isn't on your PATH, so use the app menu entry (or run $BIN/lmplayer).";;
esac
