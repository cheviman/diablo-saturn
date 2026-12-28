#!/bin/sh
# Name:         actions.sh
# Description:  The pad's actions on the PC (actions.cpp): in WSL, from the project's folder, sh tests/play/actions.sh
# Version:      0.1.0
# Created:      28-12-2026
# Author:       Sebastian Toyos
# replay.sh builds in the same folder: one at a time.
mkdir -p ~/diablo-play
exec 9> ~/diablo-play/lock
flock 9
touch logic/play.cpp
PLAY=1 LEVEL=1 BOT=tests/play/actions.cpp EXE=actions sh logic/pc.sh 
[ ! -s ~/diablo-play/undefined.txt ] || { head -5 ~/diablo-play/undefined.txt; exit 1; }
printf 'seed 01120029\n' > ~/diablo-play/actions.txt
timeout 60 ~/diablo-play/actions data/disc/LOGIC2.BIN data/disc/TABLES.BIN ~/diablo-play/actions.txt 100000 | grep -E "^(ok|FAILED|PASSED|BAD|no )" > ~/diablo-play/actions-said.txt
cat ~/diablo-play/actions-said.txt
grep -q "^PASSED" ~/diablo-play/actions-said.txt
