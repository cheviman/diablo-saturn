#!/bin/sh
# Name:         drive-options.sh
# Description:  The options in the emulator, with an empty memory at first. The title's: Spanish, the volumes down, the target found (o11), C for the healing potion, and back
#               to the title (o01 to o05). A new game and the pause's (o06 to o08), where C is the start's button again only for the menu: in
#               the game its press is said as 0080, X's. The console off and on: "options:" says the same ones again (o09, the title with
#               CONTINUE). All but o01 and o02 in Spanish. From the project's folder: sh tests/play/drive-options.sh
# Version:      0.1.1
# Created:      27-12-2026
# Modified:     01-01-2027 (0.1.1: the target's line)
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-pad} py -3.14t -u tools/drive.py - options r1850 s:o01 t:D t:A r20 s:o02 t:R r20 s:o10 t:D t:L t:L t:D t:L t:D t:A r20 s:o11 t:D t:D t:D t:A r20 s:o03 t:D t:D t:R r20 s:o04 \
 t:B t:B r40 s:o05 t:U t:A k20 p:S k23 p: r90 s:o06 p:U r12 p: r12 p:A r12 p: r60 s:o07 p:U r12 p: r12 p:U r12 p: r12 p:A r12 p: r60 s:o08 \
 p:S r12 p: r30 p:C r12 p: r30 z r1850 s:o09 > out/drive/options.log 2>&1
tail -n 3 out/drive/options.log | cut -c1-200
grep -E "^options:|^save:|kept:|^pad|no file: fonts" out/drive/options.txt
