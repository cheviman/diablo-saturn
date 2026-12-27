/**
 *    Name:         bitmap.h
 *    Description:  A picture of the whole screen at 640 x 448: a bit map of 1024 x 512 in 256 colours on NBG0, from the VDP2's
 *                  memory's start, and the VDP1's sprites over it, of 256 colours too. The title's, the splash's and the notices'.
 *    Version:      0.1.0
 *    Created:      27-12-2026 (out of title.c)
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <janus.h>

#define SCREEN_WIDTH		640
#define SCREEN_HEIGHT		448
#define BITMAP_PITCH		1024
/* What the bit map holds of the screen. Its last rows are never written: the back screen's colour is the last word of the VDP2's
 * memory (game/view.c's BACK_VRAM and src/title_main.c's), and it has to outlive this. */
#define BITMAP_BYTES		(BITMAP_PITCH * SCREEN_HEIGHT)

/* The mode, the screens off and every timing the CPU's, while the bit map is written. */
void bitmap_start(void);

/* The bit map on NBG0 with its timings; the screen is still off. False, and the CPU's timings, if they can't be given. */
bool bitmap_set(void);

/* The screens off and the bit map's memory at 0, as game/view.c expects to find it. */
void bitmap_leave(void);

void bitmap_fields_wait(uint32_t fields);

/* `to` and `from` in longs, the size taken up to one. */
void bitmap_copy(uint32_t to, const uint8_t *from, uint32_t size);
void bitmap_fill(uint32_t to, uint32_t value, uint32_t size);

#define BITMAP_COMMANDS		20	/* the most in a list */
#define BITMAP_LIST_FIRST	2	/* the first of the caller's */

/* The sprites over the bit map, their colours the 256 after its own in colour RAM. */
void bitmap_sprites_set(void);
void bitmap_sprites_leave(void);

/* A list with its clipping put; the caller puts his from BITMAP_LIST_FIRST on, and sends it with how many there are in all. */
vdp1_cmdt_t *bitmap_list_start(void);
void bitmap_list_send(uint32_t count);

/* A character of 256 colours as a sprite; 0 is transparent. */
void bitmap_sprite_put(vdp1_cmdt_t *command, uint32_t dots, uint32_t width, uint32_t height, int32_t x, int32_t y);
