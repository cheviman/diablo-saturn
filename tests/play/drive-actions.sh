#!/bin/sh
# Name:         drive-actions.sh
# Description:  actions.cpp's checks played by the disc itself, in the emulator: the spell book, telekinesis, gold, scrolls, the sections and
#               the pause. Pictures a01 to a18 and the text actions.txt in out/drive. The disc is one of its own, from the project's folder:
#               B=build-actions sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2 -DPLAY_SAY=ON -DPLAY_ACTIONS=ON -DPLAY_LEVEL=1
#               sh tests/play/drive-actions.sh
# Version:      0.1.0
# Created:      28-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-actions} py -3.14t -u tools/drive.py - actions r1750 t:S k7 s:a01 k25 s:a02 k34 s:a03 k47 s:a04 k79 s:a05 k84 s:a06 k90 s:a07 k108 s:a08 k122 s:a09 k150 s:a10 \
 k172 s:a11 k204 s:a12 k209 s:a13 k214 s:a14 k231 s:a15 k236 s:a16 k276 s:a17 k306 s:a18 k360 s:a19 k560 s:a20 k740 s:a21 k1170 r20 s:a22 > out/drive/actions.log 2>&1
grep -E "^(FAILED|PASSED|BAD)" out/drive/actions.txt
[ "$(grep -c '^PASSED' out/drive/actions.txt)" = 1 ]
