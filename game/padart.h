/**
 *    Name:         padart.h
 *    Description:  Where the pad of the CONTROLS page has its keys. Written by tools/padart.py, which draws it.
 *    Version:      0.1.0
 *    Created:      28-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdint.h>

#define PADART_WIDTH	280
#define PADART_HEIGHT	184
#define PADART_KEYS	8

/* A key lit, over the pad: by platform.h's order, A B C X Y Z L R. */
static const struct { uint8_t x, y, width, height; } PADART_LIT[PADART_KEYS] = {
	{ 176, 108, 32, 23 },
	{ 199, 97, 32, 23 },
	{ 223, 87, 32, 23 },
	{ 169, 87, 24, 19 },
	{ 189, 77, 24, 19 },
	{ 210, 68, 24, 19 },
	{ 37, 15, 80, 36 },
	{ 164, 15, 80, 36 },
};
