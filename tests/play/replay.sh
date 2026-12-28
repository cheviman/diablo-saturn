#!/bin/sh
# Name:         replay.sh
# Description:  The played game's control: the PC plays the pads that a disc said, and has to give the disc's sums. In WSL, from the
#               project's folder: sh tests/play/replay.sh [text]... (all of this folder's by itself). A text has the disc's `seed`, `pad`
#               and `sum` lines, as tools/drive.py leaves them in out/drive, and `start <level>` when the disc was built with another
#               PLAY_LEVEL than 0.
#               Each text is played in English and in Spanish: the language may change nothing either.
# Version:      0.2.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
# actions.sh builds in the same folder: one at a time.
mkdir -p ~/diablo-play
exec 9> ~/diablo-play/lock
flock 9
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
	play() { timeout 60 ~/diablo-play/logic_pc data/disc/LOGIC2.BIN data/disc/TABLES.BIN "$text" $((last + 5)) > "$work/$1.all"; }
	play English &
	SPANISH=data/disc/SPANISH.BIN play Spanish &
	wait
	for language in English Spanish; do
		grep '^sum' "$work/$language.all" | cut -d' ' -f1-3 | head -"$count" > "$work/pc"
		said=$(sed -n 's/^options: language 0, \([A-Za-z]*\).*/\1/p' "$work/$language.all")
		if [ "$count" -gt 0 ] && [ "$said" = $language ] && cmp -s "$work/disc" "$work/pc"; then echo "SAME $text $count $language"
		else echo "OTHER $text $language ($said)"; diff "$work/disc" "$work/pc" | head -4; bad=1; fi
	done
done
rm -r "$work"
exit $bad
