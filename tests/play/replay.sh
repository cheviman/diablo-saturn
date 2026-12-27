#!/bin/sh
# Name:         replay.sh
# Description:  The played game's control: the PC plays the pads that a disc said, and has to give the disc's sums. In WSL, from the
#               project's folder: sh tests/play/replay.sh [text]... (all of this folder's by itself). A text has the disc's `seed`, `pad`
#               and `sum` lines, as tools/drive.py leaves them in out/drive, and `start <level>` when the disc was built with another
#               PLAY_LEVEL than 0.
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
[ $# -gt 0 ] || set -- tests/play/town-a.txt tests/play/town-b.txt tests/play/wear.txt tests/play/walk.txt tests/play/hunt.txt
# pc.sh goes by the files' dates, and the level is only a define of play.cpp's.
build() {
	touch logic/play.cpp
	PLAY=1 LEVEL=$1 sh logic/pc.sh > /dev/null
	if [ -s ~/diablo-play/undefined.txt ]; then head -5 ~/diablo-play/undefined.txt; exit 1; fi
	built=$1
}
built=
work=$(mktemp -d)
bad=0
for text in "$@"; do
	level=$(tr -d '\r' < "$text" | sed -n 's/^start //p')
	[ "$built" = "${level:-0}" ] || build "${level:-0}"
	tr -d '\r' < "$text" | grep '^sum' | cut -d' ' -f1-3 > "$work/disc"
	count=$(wc -l < "$work/disc")
	last=$(tail -1 "$work/disc" | cut -d' ' -f2)
	timeout 60 ~/diablo-play/logic_pc data/disc/LOGIC2.BIN data/disc/TABLES.BIN "$text" $((last + 5)) | grep '^sum' | cut -d' ' -f1-3 | head -"$count" > "$work/pc"
	if [ "$count" -gt 0 ] && cmp -s "$work/disc" "$work/pc"; then echo "SAME $text $count"; else echo "OTHER $text"; diff "$work/disc" "$work/pc" | head -4; bad=1; fi
done
rm -r "$work"
exit $bad
