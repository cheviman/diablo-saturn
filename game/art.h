/**
 *    Name:         art.h
 *    Description:  The game disc's art files (notes/art-format.md): each frame packed by itself, so that one is taken out of the
 *                  cartridge when it is drawn.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ART_CODE_BITS		10
#define ART_CODES		(1 << ART_CODE_BITS)

/* As it is in the file. */
typedef struct art_frame {
	uint32_t bits;
	uint8_t x, bottom, w, h;
} art_frame_t;

typedef struct art_animation {
	uint16_t width, count, directions, none;
	art_frame_t frames[];
} art_animation_t;

/* The two codes' tables have an entry for each 10 bits: 1 << length in the high half, which takes the code out of the window by a
 * multiplication (the SH-2 shifts by fixed amounts only), then the length and the symbol. */
typedef struct art {
	const uint8_t *file;
	uint32_t *dots, *runs;
} art_t;

/* Reads a file of the disc at `to`, in whole sectors, and gives the first place after it. */
extern uint8_t *art_read(const char *name, uint8_t *to);
extern void art_open(art_t *art, const uint8_t *file);
/* Only the animations that are wanted stay, one after the other from the first one's place, and the bytes of the file that are still used
 * come back: the rest is free. Before anything is found in it. */
extern uint32_t art_keep(uint8_t *file, bool (*wanted)(const char *name));
/* NULL where the file has none by that name. */
extern const art_animation_t *art_animation_find(const art_t *art, const char *name);
/* The frame's box through a colours' table; the picture is w x h, all 0 before. */
extern void art_decode(uint8_t *picture, const art_t *art, const art_frame_t *frame, const uint8_t *table);

#ifdef __cplusplus
}
#endif
