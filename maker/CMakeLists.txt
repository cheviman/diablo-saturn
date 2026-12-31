# Name:         CMakeLists.txt
# Description:  What of the disc maker is compiled, with the computer's own compiler: Janus's image builder as a library that tools/make_disc.py
#               calls, and on Windows the program that opens the window.
#                 cmake -S maker -B build-maker -DSATDISC=<Janus>/share/janus/disc
#                 cmake --build build-maker --config Release
# Version:      0.1.0
# Created:      31-12-2026
# Author:       Sebastian Toyos

cmake_minimum_required(VERSION 3.21)
project(diablo_saturn_maker LANGUAGES C)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
# For a player who has installed nothing: the C runtime inside.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(SATDISC "" CACHE PATH "Janus's share/janus/disc")
if(NOT EXISTS "${SATDISC}/satdisc_iso.c")
	message(FATAL_ERROR "SATDISC: \"${SATDISC}\" is not a Janus's share/janus/disc")
endif()

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
add_library(satdisc SHARED "${SATDISC}/satdisc_iso.c")
set_target_properties(satdisc PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
if(MSVC)
	target_compile_definitions(satdisc PRIVATE _CRT_SECURE_NO_WARNINGS)
	target_compile_options(satdisc PRIVATE /utf-8)
endif()

if(WIN32)
	add_executable(launcher WIN32 launcher.c launcher.rc)
	set_target_properties(launcher PROPERTIES OUTPUT_NAME "Diablo Saturn")
	target_compile_definitions(launcher PRIVATE UNICODE _UNICODE _CRT_SECURE_NO_WARNINGS)
	if(MSVC)
		target_compile_options(launcher PRIVATE /utf-8 /W3)
	else()
		target_link_options(launcher PRIVATE -municode)
	endif()
endif()
