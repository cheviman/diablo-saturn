#!/bin/sh
# Name:         drive-save.sh
# Description:  The town by pad in the emulator, the pause that saves, the console off and on, and CONTINUE. Pictures n01 to n07. From the
#               project's folder: sh tests/play/drive-save.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-pad} py -3.14t -u tools/drive.py - start r1750 t:S k3 s:n01 k5 p:UR k26 p: k40 p:UL k130 p: k140 p:A k145 p: k170 k200 p:D k203 p: k230 p:A k233 p: k300 p:A k303 p: k330 p:A k333 p: \
 k350 p:B k353 p: k370 p:B k373 p: k385 p:Z k388 p: k396 s:n02 k400 p:W k403 p: k425 s:n03 k430 p:Z k433 p: k440 p:W k443 p: k450 p:QW k453 p: k470 s:n04 k480 p:QW k483 p: k500 p:S k503 p: r90 s:n05 r60 \
 z r1750 s:n06 t:A k30 s:n07 r10 > out/drive/a.log 2>&1
