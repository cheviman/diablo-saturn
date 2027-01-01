#!/bin/sh
# Name:         game.sh
# Description:  One game of tests/sweep/sweep.sh play: sh tests/sweep/game.sh <monkey> <folder> <number> <ticks>. A new game of the
#               number's seed, saved when the town is come to and at each pause, and then that save taken up again for a quarter of the
#               ticks. What was said stays in <folder>/<number>.txt; a game that failed is <number>.bad too, and one that ran out of time
#               (TIMEOUT=<seconds> for each of its two runs, 600 by itself) <number>.slow.
# Version:      0.1.1
# Created:      31-12-2026
# Modified:     01-01-2027 (0.1.1: HELPS_OFF)
# Author:       Sebastian Toyos
# By the number: it starts on the town or on one of the two levels, and every other one hunts (bot.cpp's HUNT): it stays on its level and
# goes after the monsters.
program=$1$(($3 % 3))
folder=$2
number=$3
ticks=$4
# The seed by its number, far from its neighbours.
seed=$(printf '%08x' $(((number * 2654435761 + 40503) & 4294967295)))
echo "seed $seed" > "$folder/$number.in"
# The helps that are off (logic/choices.h's bits): without HELPS_OFF, the recorded games' ones.
[ -z "$HELPS_OFF" ] || echo "helps off $HELPS_OFF" >> "$folder/$number.in"
save=$folder/$number.save
text=$folder/$number.txt
export MONKEY=$number
# A game that hunts takes up to 300 ms of the clock a tick with the sanitizers: the bot looks for its way to every monster.
limit=${TIMEOUT:-600}
if [ $((number % 2)) -eq 1 ] && [ $((number % 3)) -ne 0 ]; then export HUNT=1; fi
SAVE=$save timeout "$limit" "$program" data/disc/LOGIC2.BIN data/disc/TABLES.BIN "$folder/$number.in" "$ticks" > "$text" 2>&1
code=$?
if [ $code -eq 0 ] && [ -f "$save" ]; then
	echo "== loaded" >> "$text"
	LOAD=$save timeout "$limit" "$program" data/disc/LOGIC2.BIN data/disc/TABLES.BIN "$folder/$number.in" $((ticks / 4)) >> "$text" 2>&1
	code=$?
fi
if [ $code -eq 124 ] && ! grep -q -E "runtime error|app_fatal|missing:" "$text"; then
	# Out of time, which is neither: it may be a game that stopped, or a slow one.
	echo "slow: seed $seed (number $number) was stopped after $limit s" >> "$text"
	cp "$text" "$folder/$number.slow"
elif [ $code -ne 0 ]; then
	echo "bad: seed $seed (number $number) ended with $code" >> "$text"
	cp "$text" "$folder/$number.bad"
elif grep -q -E "runtime error|app_fatal|missing:" "$text"; then
	cp "$text" "$folder/$number.bad"
fi
