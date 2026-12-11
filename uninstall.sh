#!/bin/sh
# Removes LMPlayer. Your music is never touched.
BIN="${XDG_BIN_HOME:-$HOME/.local/bin}"
DATA="${XDG_DATA_HOME:-$HOME/.local/share}"
CFG="${XDG_CONFIG_HOME:-$HOME/.config}/lmplayer"

rm -f "$BIN/lmplayer" "$DATA/applications/lmplayer.desktop" "$DATA/icons/hicolor/256x256/apps/lmplayer.png" "$DATA/mime/packages/lmplayer-skin.xml"
update-mime-database "$DATA/mime" >/dev/null 2>&1 || true
update-desktop-database "$DATA/applications" >/dev/null 2>&1 || true
echo "Removed LMPlayer."
echo "Your settings and playlists are still in $CFG"
echo "and any skins you added are in $DATA/lmplayer/skins"
echo "Delete those folders too if you don't want them: rm -r \"$CFG\" \"$DATA/lmplayer\""
