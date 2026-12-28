/**
 *    Name:         said.h
 *    Description:  What the played disc's C files print is platform_say()'s: nothing in the disc to play, and the text in the memory
 *                  in the ones for the checks (PLAY_SAY). Not the serial port: stdout waits for the port to be free with no limit, and an emulator without it never says so: in Mednafen 1.29 the
 *                  disc stayed on the splash for good, at its first printf. CMakeLists.txt includes this before each of them.
 *    Version:      0.1.0
 *    Created:      28-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdio.h>

#include "platform.h"

/* With arguments, so that a format(printf, ...) in a header stays as it is. */
#define printf(...)	platform_say(__VA_ARGS__)
