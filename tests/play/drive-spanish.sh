#!/bin/sh
# Name:         drive-spanish.sh
# Description:  The game in Spanish in the emulator. With the console set to it (SMEM4 at 3) and nothing saved: the title (e-title.png)
#               and, without the cartridge, its notice (e-nocart.png). With the console in English, Spanish chosen in the title's options
#               and a new game: drive-pad.sh's way to Griswold, his shop, the windows and the pause (e08 to e16).
#               From the project's folder: sh tests/play/drive-spanish.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
export B=${B:-build-pad}
[ -n "$ONLY_GAME" ] || {
DISC=play py -3.14t -u tools/crash.py 1850 drive/e-title --smem 00000003 > out/drive/e-title.log 2>&1
DISC=play py -3.14t -u tools/crash.py 1850 drive/e-nocart --smem 00000003 --cart none > out/drive/e-nocart.log 2>&1
}
py -3.14t -u tools/drive.py - spanish r1850 t:D t:A r20 t:R t:B r40 t:U t:A k5 \
 p:UR k26 p: k40 p:UL k130 p: k140 p:A k145 p: k170 s:e08 k200 p:D k203 p: k230 p:A k233 p: k250 s:e09 k300 p:A k303 p: k330 p:A k333 p: k345 s:e10 \
 k350 p:B k353 p: k370 p:B k373 p: k385 p:Z k388 p: k396 s:e11 k400 p:W k403 p: k425 s:e12 k430 p:Z k433 p: k440 p:W k443 p: k450 p:QW k453 p: k470 s:e13 k480 p:QW k483 p: k500 s:e14 k510 p:QZ k513 p: k530 s:e16 k540 p:QZ k543 p: k560 p:S k563 p: r60 s:e15 > out/drive/spanish.log 2>&1
tail -n 3 out/drive/spanish.log | cut -c1-200
grep -E "^options:|heap|no file" out/drive/spanish.txt
