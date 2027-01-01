#!/bin/sh
# Name:         drive-talk.sh
# Description:  The town's people in the emulator: B from some steps away, as the game begins, and A after the console was turned off and on
#               with the game saved. Pictures t01 to t06 in out/drive. From the project's folder: sh tests/play/drive-talk.sh
# Version:      0.1.0
# Created:      01-01-2027
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-pad} py -3.14t -u tools/drive.py - talkend r1750 t:S r350 k5 p:UR k26 p: k40 p:UL k105 p: k118 s:t01 p:B k121 p: k170 s:t02 \
 t:B r30 t:B r40 t:S r60 s:t03 z r1750 t:S k5 s:t04 p:UR k26 p: k40 p:UL k105 p: k118 s:t05 p:A k121 p: k170 s:t06 r10 > out/drive/talk.log 2>&1
