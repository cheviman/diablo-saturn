#!/bin/sh
# Name:         drive-pad.sh
# Description:  The played game by pad in the emulator, from the power on: title, shop, windows, pause, the walk to level 1. Pictures p01 to
#               p23 and the text padend.txt in out/drive. From the
#               project's folder: sh tests/play/drive-pad.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-pad} py -3.14t -u tools/drive.py - padend r1300 s:p01 r150 s:p02 r150 s:p03 r150 s:p04 t:S r30 s:p05 r100 t:S r200 s:p06 k1 r6 s:p07 w:town0 \
 k5 p:UR k26 p: k40 p:UL k130 p: k140 p:A k145 p: k170 s:p08 k200 p:D k203 p: k230 p:A k233 p: k250 s:p09 k300 p:A k303 p: k330 p:A k333 p: k345 s:p10 \
 k350 p:B k353 p: k370 p:B k373 p: k385 p:Z k388 p: k396 s:p11 k400 p:W k403 p: k425 s:p12 k430 p:Z k433 p: k440 p:W k443 p: k450 p:QW k453 p: k470 s:p13 k480 p:QW k483 p: k500 s:p14 k510 p:S k513 p: r60 s:p15 \
 l:town0 p:UR k15 p:U k31 p:UR k39 p:U k63 p:UR k90 p:U k106 p:UR k114 p:U k150 s:p16 k234 p:UL k300 s:p17 k474 p:U k490 p:UR k498 p:R k514 p:UR k522 p:U k538 p: k552 p:R r5 p: r40 p:UR r5 p: r60 s:p18 r300 s:p19 r400 s:p20 r300 s:p21 r200 s:p22 p:DR r60 s:p23 p: r10 > out/drive/pad.log 2>&1
