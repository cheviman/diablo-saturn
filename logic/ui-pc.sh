#!/bin/sh
# Name:         ui-pc.sh
# Description:  Builds the interface's test with a PC's g++ (WSL): sh logic/ui-pc.sh, from the project's folder. It is the game that is
#               played (logic/pc.sh with PLAY=1) with game/ui.cpp in it and tests/ui/ui_pc.cpp around it. ~/diablo-ui/ui_pc.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
OUT=${OUT:-$HOME/diablo-ui}
mkdir -p "$OUT/gen"
FLAGS="-std=gnu++23 -O1 -ffunction-sections -fdata-sections -fno-rtti -fno-exceptions -fstack-usage -w -g -DUSE_SDL3 -DNONET -DNOSOUND -DUNPACKED_MPQS -DUNPACKED_SAVES -DDISABLE_DEMOMODE -DNDEBUG -DDVL_EXCEPTIONS=0 -DDEVILUTIONX_RESAMPLER_SPEEX -DDEVILUTIONX_DEFAULT_RESAMPLER=Speex -DDIABLO_UI -DPLAY_LEVEL=${LEVEL:-0} -include logic/shim/prelude.h -Ilogic/shim -Ilogic -Igame -Iupstream/devilutionx/Source -Iupstream/devilutionx/3rdParty/tl"
# What the interface gives for real goes from the logic's stubs: copies without those lines.
sed '/IsPointWithinClx\|7ClxDrawERKNS\|ClearClxDrawCache/{/^QUIET/d}' logic/noscreen.cpp | cmp -s - "$OUT/gen/noscreen.cpp" 2>/dev/null ||
	sed '/IsPointWithinClx\|7ClxDrawERKNS\|ClearClxDrawCache/{/^QUIET/d}' logic/noscreen.cpp > "$OUT/gen/noscreen.cpp"
sed '/^int GetLineWidth(/,/^}/d; /^int GetLineHeight(/d; /^std::string WordWrapString(/d' logic/base.cpp > "$OUT/gen/base.new"
cmp -s "$OUT/gen/base.new" "$OUT/gen/base.cpp" 2>/dev/null || cp "$OUT/gen/base.new" "$OUT/gen/base.cpp"
export OUT FLAGS
sources() {
	{ cat logic/some.txt; grep -v '^#' logic/ui-sources.txt; } | tr -d '\r' | while read -r name; do
		[ -n "$name" ] || continue
		if grep -qx "$name" logic/play-without.txt; then continue; fi
		if [ -e "patched-play/$name" ]; then echo "patched-play/$name"
		elif [ -e "patched/$name" ]; then echo "patched/$name"
		else echo "upstream/devilutionx/Source/$name"; fi
	done
	# The played game's own files are pc.sh's, with the copies here and the test in place of nopicture.cpp.
	for name in $(sed -n 's/^\tMAIN="\(.*\)"$/\1/p' logic/pc.sh | sed 's/\${[A-Z]*:-\([^}]*\)}/\1/g') logic/assets.cpp logic/pc.cpp logic/language.cpp logic/inflate.cpp logic/stubs.cpp; do
		case $name in logic/noscreen.cpp|logic/nopicture.cpp|logic/pcstats.cpp) ;; *) echo "$name" ;; esac
	done
	for name in "$OUT/gen/noscreen.cpp" "$OUT/gen/base.cpp" game/ui.cpp game/chart.c tests/ui/ui_pc.cpp; do echo "$name"; done
}
object() { echo "$1" | sed "s|^$OUT/||" | tr / _; }
sources | sort -u |
	xargs -P 16 -I{} sh -c 'o=$OUT/$(echo {} | sed "s|^$OUT/||" | tr / _).o; [ "$o" -nt "{}" ] && [ "$o" -nt game/ui.h ] || nice g++ $FLAGS -c {} -o $o || { rm -f $o; echo "FAILED {}"; }' 2>&1 | grep -E "FAILED|error" | head -30
g++ -no-pie -Wl,--gc-sections -Wl,--no-demangle -Wl,--wrap=platform_tables_done $(sources | while read -r s; do echo "$OUT/$(object "$s").o"; done) -o "$OUT/ui_pc" 2> "$OUT/link.txt" || rm -f "$OUT/ui_pc"
grep -o "undefined reference to .*" "$OUT/link.txt" | sort | uniq -c | sort -rn > "$OUT/undefined.txt"
echo "undefined: $(wc -l < "$OUT/undefined.txt")"
[ -e "$OUT/ui_pc" ] || { grep -v "undefined reference" "$OUT/link.txt" | head -5; exit 1; }
