#!/bin/sh
# Name:         sweep.sh
# Description:  Thousands of new games on the PC, in WSL, from the project's folder, with data/disc made:
#                   sh tests/sweep/sweep.sh fit [seeds] [first]
#               makes the town and both levels of each seed (tests/sweep/fit.cpp) and tools/room.py says what the cartridge takes and
#               which don't fit; 200 seeds by itself, 5,000 for a long run.
#               With FIT_USE=1 every door, barrel, chest and the rest is used too, the level left and come back to, and a piece the tiles
#               weren't kept for is a failure.
#                   sh tests/sweep/sweep.sh play [seeds] [first]
#               plays each seed with tests/sweep/monkey.cpp (both levels, the stairs, deaths, the windows, and a game saved and taken
#               up again), with the address and the undefined behaviour sanitizers; 16 seeds by itself, a few hundred for a long run.
#               JOBS=<n> runs so many at once (12 by itself), TICKS=<n> is how long each game of `play` lasts (6000, five minutes),
#               TIMEOUT=<seconds> is what each game may take (600), and SANITIZE= (empty) plays without the sanitizers, and HELPS_OFF=4 as a
#               player's first game, with the attack a blow and the other helps on. One game is
#               tests/sweep/game.sh. What each said stays in out/sweep/, and the programs in ~/diablo-fit and ~/diablo-monkey. Ends
#               with 1 when something failed, 2 when a game only ran out of time.
# Version:      0.1.0
# Created:      31-12-2026
# Author:       Sebastian Toyos
mode=${1:-fit}
jobs=${JOBS:-12}
[ -f data/disc/LOGIC2.BIN ] || { echo "no data/disc: make it first (README.md, Steps)"; exit 1; }
out=out/sweep
mkdir -p "$out"

# build <program> <folder> <pc.sh's settings...>
build() {
	name=$1
	folder=$2
	shift 2
	env PLAY=1 LEVEL=0 DEST="$folder" EXE="$name" "$@" sh logic/pc.sh > /dev/null
	[ ! -s "$folder/undefined.txt" ] || { head -5 "$folder/undefined.txt"; exit 1; }
	[ -x "$folder/$name" ] || { grep -m5 error "$folder/link.txt"; echo "$name was not built"; exit 1; }
}

# The share of the seeds that job $1 of $jobs takes: its first and how many.
share() {
	each=$(((seeds + jobs - 1) / jobs))
	at=$((first + $1 * each))
	left=$((first + seeds - at))
	[ $left -lt $each ] && each=$left
}

case $mode in
fit)
	seeds=${2:-200}
	first=${3:-0}
	build fit "$HOME/diablo-fit" GAME=tests/sweep/fit.cpp
	echo "seed 1" > "$out/none.txt"
	rm -f "$out"/fit-*.txt
	started=$(date +%s)
	i=0
	while [ $i -lt $jobs ]; do
		share $i
		[ $each -gt 0 ] && FIT_SEEDS=$at:$each "$HOME/diablo-fit/fit" data/disc/LOGIC2.BIN data/disc/TABLES.BIN "$out/none.txt" 0 > "$out/fit-$i.txt" &
		i=$((i + 1))
	done
	wait
	echo "$seeds seeds made in $(($(date +%s) - started)) s"
	bad=0
	if grep -h "^fail\|^app_fatal" "$out"/fit-*.txt; then bad=1; fi
	if [ -n "$FIT_USE" ]; then
		echo "pieces shown that weren't kept: $(cat "$out"/fit-*.txt | grep -c "^grew"); levels that would without the doors closed: $(cat "$out"/fit-*.txt | grep -c "^control")"
		if grep -h -m5 "^grew" "$out"/fit-*.txt; then bad=1; fi
	fi
	python3 tools/room.py "$out"/fit-*.txt || bad=1
	exit $bad
	;;
play)
	seeds=${2:-16}
	first=${3:-0}
	ticks=${TICKS:-6000}
	san=${SANITIZE--fsanitize=address,undefined}
	# A program for each level that a game starts on: the town, and each of the dungeon's two.
	folder="$HOME/diablo-monkey${san:+-san}"
	for level in 0 1 2; do
		touch logic/play.cpp
		build monkey$level "$folder" LEVEL=$level BOT=tests/sweep/monkey.cpp EXTRA="$san -g -fno-sanitize-recover=all"
	done
	program="$folder/monkey"
	rm -rf "$out/play"
	mkdir -p "$out/play"
	started=$(date +%s)
	seq "$first" $((first + seeds - 1)) | xargs -P "$jobs" -I{} sh tests/sweep/game.sh "$program" "$out/play" {} "$ticks"
	echo "$seeds games of $ticks ticks in $(($(date +%s) - started)) s"
	if ls "$out"/play/*.bad > /dev/null 2>&1; then
		for f in "$out"/play/*.bad; do
			echo "== $f"
			grep -m3 -E "ERROR|runtime error|app_fatal|missing:|hole:|^bad" "$f"
		done
		exit 1
	fi
	if grep -H "^hole:" "$out"/play/*.txt; then exit 1; fi
	if ls "$out"/play/*.slow > /dev/null 2>&1; then
		# Each is to be run alone, with more time: sh tests/sweep/sweep.sh play 1 <number>, with TIMEOUT=7200.
		tail -qn1 "$out"/play/*.slow
		exit 2
	fi
	echo "all of them played"
	;;
*)
	echo "sh tests/sweep/sweep.sh fit|play [seeds] [first]"
	exit 1
	;;
esac
