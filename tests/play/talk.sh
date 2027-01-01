#!/bin/sh
# Name:         talk.sh
# Description:  Everybody in town can be talked to, from every side (talk.cpp): in WSL, from the project's folder, sh tests/play/talk.sh
# Version:      0.1.0
# Created:      01-01-2027
# Author:       Sebastian Toyos
mkdir -p ~/diablo-talk
exec 9> ~/diablo-talk/lock
flock 9
touch logic/play.cpp
DEST=$HOME/diablo-talk PLAY=1 LEVEL=0 BOT=tests/play/talk.cpp EXE=talk sh logic/pc.sh
[ ! -s ~/diablo-talk/undefined.txt ] || { head -5 ~/diablo-talk/undefined.txt; exit 1; }
printf 'seed 01120029\n' > ~/diablo-talk/talk.txt
timeout 60 ~/diablo-talk/talk data/disc/LOGIC2.BIN data/disc/TABLES.BIN ~/diablo-talk/talk.txt 100000 > ~/diablo-talk/said.txt
grep -E "FAILED.* 1 steps|talks|^PASSED|^BAD" ~/diablo-talk/said.txt
grep -q "^PASSED" ~/diablo-talk/said.txt
