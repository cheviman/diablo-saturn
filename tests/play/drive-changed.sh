#!/bin/sh
# Name:         drive-changed.sh
# Description:  A changed button in the dungeon, in the emulator: in the title's options C takes the healing potion, then the walk of
#               drive-walk.sh down to level 1, and there C is pressed: a potion of the belt goes (c02, before; c03, after) and the press is said
#               as 0080, X's. From the project's folder: sh tests/play/drive-changed.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
awk '$1 == "pad" && $2 < 650' tests/play/walk-bot.txt > out/drive/walk-down.txt
B=${B:-build-pad} py -3.14t -u tools/drive.py - changed r1850 t:D t:A t:D t:D t:D t:D t:D t:A t:D t:D t:R r20 s:c01 t:B t:B r40 t:U t:A f:out/drive/walk-down.txt k660 p: k690 s:c02 \
 p:C k696 p: k720 s:c03 r10 > out/drive/changed.log 2>&1
tail -n 2 out/drive/changed.log | cut -c1-200
grep -E "^options:|made:|^pad (69|70)" out/drive/changed.txt
