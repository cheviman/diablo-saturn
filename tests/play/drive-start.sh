#!/bin/sh
# Name:         drive-start.sh
# Description:  The start in the emulator, and each of its notices. With no cartridge and with one of 1 MB, NOCART (q00, q01), its fire
#               burning (q00, q02, q03). With the one of 4 MB: the splash and the title (q10 to q17); the backup memory full (q20), and A
#               goes on to the title (q21), to the game and to the pause, which says it isn't saved (q22); not formatted (q30, q31); a
#               saved game (q40, the pause), whose title has CONTINUE (q41), and damaged (q42), whose title hasn't (q43). From the
#               project's folder: sh tests/play/drive-start.sh
#               The memory's error (NOSAVE) isn't tried: //? how to have the BIOS's library give one.
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
export B=${B:-build-pad}
drive() { name=$1; shift; py -3.14t -u tools/drive.py - "$name" "$@" > "out/drive/$name.log" 2>&1; }
# Two at a time, or with ONE=1 one after the other, when the machine is shared.
{
	CART=none drive startnone r1300 s:q00 r6 s:q02 r6 s:q03
	CART=ram-1m drive start1m r1300 s:q01
	drive start r860 s:q10 r20 s:q11 r20 s:q12 r60 s:q13 r60 s:q14 r100 s:q15 r100 s:q16 r500 s:q17
	drive startfull r900 m:full r1100 s:q20 t:A r500 s:q21 t:S k20 p:S k23 p: r90 s:q22
	drive startblank r900 m:blank r1100 s:q30 t:A r500 s:q31
} &
[ -z "$ONE" ] || wait
drive startkept r1850 t:S k20 p:S k23 p: r90 s:q40 z r1850 s:q41 z r900 m:damage r1100 s:q42 t:A r500 s:q43 &
wait
for name in startnone start1m start startblank startfull startkept; do
	echo "== $name"
	tail -n 4 "out/drive/$name.log" | cut -c1-200
	grep -E "^save:|kept:|cartridge$|can't|^no " "out/drive/$name.txt"
done
