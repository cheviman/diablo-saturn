#!/bin/sh
# Name:         pc.sh
# Description:  Builds the logic's control with a PC's g++ (WSL): sh logic/pc.sh, from the project's folder. The objects go to ~/diablo-logic.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
# With FAST=1, the files of patched/ in place of the original's, in ~/diablo-logic-fast.
# With PLAY=1, the game that is played (logic/play.cpp), in ~/diablo-play: patched-play/ over patched/ over the original's.
# GAME=<source> in place of logic/play.cpp (tests/sweep/fit.cpp), with DEST=<folder> for its objects.
# BOT=<source> plays it in place of logic/bot.cpp, into a program of the name EXE (tests/play/actions.sh).
OUT=$HOME/diablo-logic${FAST:+-fast}
MAIN="logic/main.cpp logic/nopicture.cpp"
if [ -n "$PLAY" ]; then
	OUT=${DEST:-$HOME/diablo-play}
	MAIN="${GAME:-logic/play.cpp} logic/kept.cpp logic/choices.cpp logic/sounds.cpp ${BOT:-logic/bot.cpp} logic/pad.cpp logic/store.cpp logic/noscreen.cpp logic/pcstats.cpp"
	MORE=-DPLAY_LEVEL=${LEVEL:-0}
fi
mkdir -p "$OUT"
# EXTRA: more for the compiler and the linker, such as a sanitizer.
FLAGS="$EXTRA -std=gnu++23 -O1 -ffunction-sections -fdata-sections -fno-rtti -fno-exceptions -w -DUSE_SDL3 -DNONET -DNOSOUND -DUNPACKED_MPQS -DUNPACKED_SAVES -DDISABLE_DEMOMODE -DNDEBUG -DDVL_EXCEPTIONS=0 -DDEVILUTIONX_RESAMPLER_SPEEX -DDEVILUTIONX_DEFAULT_RESAMPLER=Speex -include logic/shim/prelude.h -Ilogic/shim -Ilogic -Iupstream/devilutionx/Source -Iupstream/devilutionx/3rdParty/tl $MORE"
export OUT FLAGS
# One source a line, each from where it is taken.
sources() {
	while read -r name; do
		name=$(echo "$name" | tr -d '\r')
		if [ -n "$PLAY" ] && grep -qx "$name" logic/play-without.txt; then continue; fi
		if [ -n "$PLAY" ] && [ -e "patched-play/$name" ]; then echo "patched-play/$name"
		elif [ -n "$PLAY$FAST" ] && [ -e "patched/$name" ]; then echo "patched/$name"
		else echo "upstream/devilutionx/Source/$name"; fi
	done < logic/some.txt
	for name in $MAIN logic/base.cpp logic/assets.cpp logic/pc.cpp logic/language.cpp logic/inflate.cpp logic/stubs.cpp; do echo "$name"; done
}
sources | sort -u |
	xargs -P 10 -I{} sh -c 'o=$OUT/$(echo {} | tr / _).o; [ "$o" -nt "{}" ] || nice g++ $FLAGS -c {} -o $o || { rm -f $o; echo "FAILED {}"; }' 2>&1 | grep -E "FAILED|error" | head -20
# Only the objects of the sources of now, and no program of before if one of them has an error.
rm -f "$OUT/${EXE:-logic_pc}"
g++ $EXTRA -no-pie -Wl,--gc-sections -Wl,--no-demangle $(sources | tr / _ | sed "s|^|$OUT/|; s|$|.o|") -o "$OUT/${EXE:-logic_pc}" 2> "$OUT/link.txt"
grep -o "undefined reference to .*" "$OUT/link.txt" | sort | uniq -c | sort -rn > "$OUT/undefined.txt"
wc -l < "$OUT/undefined.txt"
