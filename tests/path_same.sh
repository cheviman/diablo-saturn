#!/bin/sh
# Name:         path_same.sh
# Description:  Builds and runs path_same.cpp in WSL: sh tests/path_same.sh, from the project's folder.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
O=$HOME/diablo-path
mkdir -p $O
F="-std=gnu++23 -O2 -w -include logic/shim/prelude.h -Ilogic/shim -Ilogic -Iupstream/devilutionx/Source -Iupstream/devilutionx/3rdParty/tl"
g++ $F -Ddevilution=path_old -DPATH_NAME=PathOld '-DPATH_FILE="../upstream/devilutionx/Source/engine/path.cpp"' -c tests/path_one.cpp -o $O/old.o &
g++ $F -Ddevilution=path_new -DPATH_NAME=PathNew '-DPATH_FILE="../patched/engine/path.cpp"' -c tests/path_one.cpp -o $O/new.o &
g++ -O2 -c tests/path_same.cpp -o $O/same.o
g++ $F -Ddevilution=path_old -c upstream/devilutionx/Source/crawl.cpp -o $O/crawl_old.o &
g++ $F -Ddevilution=path_new -c upstream/devilutionx/Source/crawl.cpp -o $O/crawl_new.o &
wait
g++ $O/old.o $O/new.o $O/same.o $O/crawl_old.o $O/crawl_new.o -o $O/path_same && for seed in 1 2 3 4; do timeout 100 $O/path_same $seed & done
wait
