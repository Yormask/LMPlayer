#!/bin/sh
# Removes LMPlayer. Your music is never touched.
BIN="${XDG_BIN_HOME:-$HOME/.local/bin}"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CFG="${XDG_CONFIG_HOME:-$HOME/.config}/lmplayer"

rm -f "$BIN/lmplayer" "$DATA/applications/lmplayer.desktop" "$DATA/icons/hicolor/256x256/apps/lmplayer.png"
rm -rf "$DATA/lmplayer"
update-desktop-database "$DATA/applications" >/dev/null 2>&1 || true
echo "Removed LMPlayer."
echo "Your settings and playlists are still in $CFG"
echo "Delete that folder too if you don't want them: rm -r \"$CFG\""
