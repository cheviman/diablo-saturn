/**
 *    Name:         chart.h
 *    Description:  The level's map over the game that goes on, a second plane of the VDP2's: NBG1, 16 colours, scrolled with the hero.
 *                  Its dots are the original's own (automap.cpp), asked for a block at a time. game/view.c has it in its frame.
 *    Version:      0.1.0
 *    Created:      01-01-2027
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The chart's measures at the original's scale of 50, in dots: a big tile, 2 x 2 of the level's, is a diamond of 32 x 16. */
#define CHART_TILES		40	/* big tiles a side */
#define CHART_BLOCK		32	/* a block's side */
#define CHART_TILE_X(x, y)	((((x) - (y)) * 16) + 704)	/* the middle of the big tile (x, y) */
#define CHART_TILE_Y(x, y)	((((x) + (y)) * 8) + 64)
#define CHART_ARROW_WIDTH	40	/* the hero's arrow, its middle in the picture's */
#define CHART_ARROW_HEIGHT	24
#define CHART_ARROWS		8	/* by the game's directions */

/* The VDP2's memory that it has: its cells and its tables, behind the floor's. */
#define CHART_BYTES		0xD800UL
#define CHART_PAGES		2	/* of names, side by side: 1024 x 512 dots, which the chart goes round */

typedef struct chart_source {
	/* The dots of a block whose corner is at `left`, `top`, in the game's colours; they come clear, CHART_BLOCK a line. */
	void (*draw)(uint8_t *dots, int32_t left, int32_t top);
	/* What a big tile's drawing is made from, 0 if the hero hasn't seen it. */
	uint16_t (*state)(uint32_t x, uint32_t y);
} chart_source_t;

/* The plane's memory, as game/view.c placed it: CHART_BYTES of characters, the first one's number in a name, its names, and its 16 colours
 * in the colour RAM, number `palette` of them. */
extern void chart_init(volatile uint32_t *cells, uint32_t cell_first, volatile uint32_t *names, uint32_t palette);
/* A level starts: nothing of the last one's stays. NULL, there is no chart. */
extern void chart_start(const chart_source_t *source);
/* Its colours, from the level's. */
extern void chart_colours_set(volatile uint16_t *to, const uint16_t *colours);
/* The dot of the chart that is at the screen's corner from now on. */
extern void chart_place(int32_t left, int32_t top);
/* Draws one block that the screen has and isn't there, or looks for changes in a few tiles: false, no block is left to draw. `scratch` is
 * CHART_BLOCK x CHART_BLOCK bytes, lost after. */
extern bool chart_work(uint8_t *scratch);
/* Whether a block of the screen is still to be drawn, as far as it is known. */
extern bool chart_waits(void);

#ifdef __cplusplus
}
#endif
