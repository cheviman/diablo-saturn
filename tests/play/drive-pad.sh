#!/bin/sh
# Name:         drive-pad.sh
# Description:  The played game by pad in the emulator, from the power on: title, shop, the sections and the pause; the walk to the
#               levels is drive-walk.sh's. Pictures p01 to p15, p24 and p25, and the text padend.txt in out/drive. From the project's folder: sh tests/play/drive-pad.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-pad} py -3.14t -u tools/drive.py - padend r1300 s:p01 r150 s:p02 r150 s:p03 r150 s:p04 t:S r30 s:p05 r100 t:S r200 s:p06 k1 r6 s:p07 \
 k5 p:UR k26 p: k40 p:UL k130 p: k140 p:A k145 p: k170 s:p08 k200 p:D k203 p: k230 p:A k233 p: k250 s:p09 k300 p:A k303 p: k330 p:A k333 p: k345 s:p10 \
 k350 p:B k353 p: k370 p:B k373 p: k385 p:Z k388 p: k396 s:p11 k400 p:W k403 p: k425 s:p12 k430 p:W k433 p: k450 s:p13 k455 p:W k458 p: k480 s:p14 \
 k485 p:W k488 p: r60 s:p24 t:Q r40 s:p25 t:B r30 p:S r6 p: r60 s:p15 r10 > out/drive/pad.log 2>&1
