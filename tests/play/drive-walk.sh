#!/bin/sh
# Name:         drive-walk.sh
# Description:  The walk town, cathedral, level 1, level 2 and back in the emulator, with walk-bot.txt's pads. Pictures w01 to w13. From the
#               project's folder: sh tests/play/drive-walk.sh
# Version:      0.1.0
# Created:      27-12-2026
# Author:       Sebastian Toyos
mkdir -p out/drive
B=${B:-build-pad} py -3.14t -u tools/drive.py - walk r1750 t:S f:tests/play/walk-bot.txt k300 s:w01 k480 s:w02 k540 s:w03 k570 s:w04 k640 s:w05 k750 s:w06 k820 s:w07 k900 s:w08 k1100 s:w09 k1300 s:w10 k1501 p: k1505 \
 p:Z k1508 p: k1520 s:w11 p:Z k1523 p: k1530 p:R k1533 p: k1545 s:w12 p:R k1548 p: k1555 p:QR k1558 p: k1570 s:w13 p:QR k1573 p: k1580 r60 > out/drive/walk.log 2>&1
