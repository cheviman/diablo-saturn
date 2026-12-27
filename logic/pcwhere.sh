#!/bin/sh
# Name:         pcwhere.sh
# Description:  Runs the PC's control and names the functions of a crash: sh logic/pcwhere.sh, in WSL.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
sh logic/pcrun.sh > build-logic/pc.txt 2>&1
grep -v '\[0x' build-logic/pc.txt
grep -o '\[0x[0-9a-f]*\]' build-logic/pc.txt | tr -d '[]' | xargs -r addr2line -f -C -e ~/diablo-logic/logic_pc | grep -v '^??' | cut -c1-130
