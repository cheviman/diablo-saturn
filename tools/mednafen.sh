#!/bin/sh
# Name:         mednafen.sh
# Description:  A disc in Mednafen, in WSL, from the project's folder: sh tools/mednafen.sh <name> <the disc's folder> <its .cue> <seconds>.
#               A sheet of 20 pictures over the whole run goes to out/mednafen/<name>.png. It has no pad: it shows that the disc boots
#               to the title in an emulator that isn't chevoz (a disc that waited for the serial port hung there).
# Version:      0.1.0
# Created:      28-12-2026
# Author:       Sebastian Toyos
name=$1; from=$2; cue=$3; seconds=$4
[ -f "$from/$cue" ] || { echo "no $from/$cue"; exit 1; }
home=$(mktemp -d "$HOME/diablo-mednafen.XXXXXX") || exit 1
trap 'rm -rf "$home"' EXIT
mkdir -p "$home/disc" "$home/firmware" out/mednafen
cp -r "$from"/. "$home/disc/"
cp "$HOME"/.mednafen/firmware/* "$home/firmware/"
cp "$HOME/.mednafen/mednafen.cfg" "$home/"
MEDNAFEN_HOME=$home timeout -s INT "$seconds" nice mednafen -sound 0 -nothrottle 1 -ss.cart extram4 -qtrecord "$home/h.mov" -qtrecord.vcodec cscd \
	"$home/disc/$cue" > "$home/log.txt" 2>&1
frames=$(ffprobe -v error -select_streams v -show_entries stream=nb_frames -of csv=p=0 "$home/h.mov" | tr -dc 0-9)
[ "${frames:-0}" -ge 20 ] || { echo "no movie"; tail -5 "$home/log.txt"; exit 1; }
ffmpeg -v error -y -threads 4 -i "$home/h.mov" -vf "select='not(mod(n\,$((frames / 20))))',scale=320:240:flags=neighbor,tile=5x4" \
	-fps_mode vfr -frames:v 1 "out/mednafen/$name.png" && echo "$name: $frames frames, out/mednafen/$name.png"
