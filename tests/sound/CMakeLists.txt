# Name:         CMakeLists.txt
# Description:  The test disc of game/sound.c. From the project's folder, after tools/packsound.py:
#   cmake -S tests/sound -B build-sound -G Ninja --toolchain <Janus>/share/janus/cmake/sh2eb-elf.cmake -DJanus_DIR=<Janus>/share/janus/cmake
#   cmake --build build-sound -j 6
#   py -3.14t -u -I tests/sound/run.py
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos

cmake_minimum_required(VERSION 3.21)
project(diablo_sound LANGUAGES C ASM)

find_package(Janus 0.1 REQUIRED)

set(_root ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(_sound ${_root}/data/disc/sound)
file(GLOB _files CONFIGURE_DEPENDS ${_sound}/*.SND)

saturn_add_disc(soundtest
	SOURCES main.c ${_root}/game/sound.c
	FILES ${_sound}/SFX.BIN ${_files}
	AUDIO_TRACKS ${_sound}/tracks/TOWN.WAV ${_sound}/tracks/DUNGEON.WAV ${_sound}/tracks/INTRO.WAV
	IP_TITLE "DIABLO SOUND"
)
saturn_add_sound_driver(soundtest)
target_include_directories(soundtest PRIVATE ${_root}/game ${_root}/src)
target_compile_options(soundtest PRIVATE -O2 -Wall -Wextra)
