#!/bin/sh
# Name:         disc.sh
# Description:  Builds a disc with the machine's own CMake: sh tools/disc.sh <measure_disc, logic_disc, game_disc or play_disc> [more for CMake], from the project's folder.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
J=${JANUS:-D:/vs-cheviman/diablo-saturn/janus}
C="/c/Program Files/CMake/bin/cmake.exe"
T=$1
shift
# The link's pieces in a folder of its own, and the make that runs them.
mkdir -p ${B:-build}/tmp
TMP=D:/vs-cheviman/diablo-saturn/${B:-build}/tmp
TEMP=$TMP
TMPDIR=$TMP
MAKE=D:/vs-cheviman/diablo-saturn/out/lto/ltomake.exe
export TMP TEMP TMPDIR MAKE
if [ ! -f out/lto/ltomake.exe ]; then
	mkdir -p out/lto
	/c/Windows/Microsoft.NET/Framework64/v4.0.30319/csc.exe //nologo '//out:out\\lto\\ltomake.exe' 'tools\\lto_make.cs' || exit 1
fi
"$C" -S . -B ${B:-build} -G Ninja --toolchain $J/share/janus/cmake/sh2eb-elf.cmake -DJanus_DIR=$J/share/janus/cmake "$@" > ${B:-build}/configure.txt 2>&1 || { tail -15 ${B:-build}/configure.txt; exit 1; }
nice "$C" --build ${B:-build} --target $T -j 14 > ${B:-build}/build.txt 2>&1 || { grep -E "error|undefined|janus.x|overflow|multiple" ${B:-build}/build.txt | head -20; tail -4 ${B:-build}/build.txt | cut -c1-300; exit 1; }
tail -2 ${B:-build}/build.txt
