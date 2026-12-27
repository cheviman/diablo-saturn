#!/bin/sh
# Name:         drive-hunt.sh
# Description:  The fight on level 2 in the emulator, that the disc plays by itself (README.md, `build-play`). Pictures h01 to h16. From the
#               project's folder: sh tests/play/drive-hunt.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-play} py -3.14t -u tools/drive.py - huntend r1600 s:h01 r500 s:h02 k30 s:h03 k75 s:h04 k187 s:h05 k345 s:h06 k486 s:h07 k720 s:h08 k1012 s:h09 k1096 s:h10 k1160 s:h11 k1244 s:h12 k1397 s:h13 k1430 s:h14 k1470 s:h15 k1499 s:h16 r30 > out/drive/hunt.log 2>&1
