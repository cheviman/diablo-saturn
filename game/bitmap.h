/**
 *    Name:         bitmap.h
 *    Description:  A picture of the whole screen at 640 x 448, a bit map of 256 colours on NBG0 (Janus's scroll_plane.h), and the VDP1's
 *                  sprites over it, of 256 colours too (draw_list.h, sprite_vram.h). The title's, the splash's and the notices'.
 *    Version:      0.2.0
 *    Created:      27-12-2026 (out of title.c)
 *    Modified:     29-12-2026 (0.2.0: on Janus's planes, list and sprite memory, and no longer by hand)
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include <draw_list.h>

#define SCREEN_WIDTH		640
#define SCREEN_HEIGHT		448
#define BITMAP_PITCH		1024	/* the smallest bit map that holds the screen is of 1024 x 512 (ST-058-R2 Table 4.9) */
#define BITMAP_COLOURS		256
#define BITMAP_SPRITE_COLOURS	256	/* the sprites' first one in colour RAM, after the picture's */
/* The sprites' memory is given in blocks of this. */
#define BITMAP_BLOCK		1024
#define BITMAP_BLOCKS(size)	(((size) + BITMAP_BLOCK - 1) & ~(BITMAP_BLOCK - 1U))

/* The bytes of a list of up to `commands` sprites, with its first tables and its end. */
#define BITMAP_LIST_SIZE(commands)	DRAW_LIST_MEMORY_SIZE((commands) + DRAW_LIST_PREAMBLE_COUNT + DRAW_LIST_END_COUNT)

/* Where the lists are made, before the first bitmap_sprites_room: BITMAP_LIST_SIZE bytes on DRAW_LIST_MEMORY_ALIGN, in high work RAM, for
 * the SCU's DMA sends them. They are the caller's again after bitmap_sprites_leave. */
void bitmap_list_memory_set(void *memory, uint32_t size);

/* The mode, the screens off and every timing the CPU's, while the bit map is written. */
void bitmap_start(void);

/* The bit map at 0 with its colours, and where its first dot is. The screen is still off, and until the next field waited for, the CPU
 * writes in it at its best: its timings go to the VDP2 then. */
uint32_t bitmap_set(const uint16_t colours[BITMAP_COLOURS]);

/* The screens off and the VDP2's memory at 0, as game/view.c expects to find it. */
void bitmap_leave(void);

void bitmap_fields_wait(uint32_t fields);

/* `to` and `from` in longs, the size taken up to one. */
void bitmap_copy(uint32_t to, const uint8_t *from, uint32_t size);
void bitmap_fill(uint32_t to, uint32_t value, uint32_t size);

/* The VDP1's memory: lists of up to `commands` sprites, `size` bytes of characters (a sum of BITMAP_BLOCKS) and `tables` tables of 16
 * colours, for sprite_vram_alloc to give. */
void bitmap_sprites_room(uint32_t commands, uint32_t size, uint32_t tables);

/* The sprites over the bit map, their colours from BITMAP_SPRITE_COLOURS on. */
void bitmap_sprites_set(void);
/* None of them, and their memory given back. */
void bitmap_sprites_leave(void);

/* Between draw_list_begin and bitmap_list_send: a character of 256 colours, over the ones before it; 0 is transparent. */
void bitmap_sprite_add(uint32_t dots, uint32_t width, uint32_t height, int32_t x, int32_t y);
/* The frame's list to the VDP1, and waits until it is the one that it draws. */
void bitmap_list_send(void);
