/**
 *    Name:         main.c
 *    Description:  The measuring disc: a Diablo dungeon at 640 x 448, walked by itself, with what each field costs.
 *
 *                  The floor and the walls are a plane of the VDP2, NBG0, in 8x8 cells of 256 colours: a ring of 704x352 dots
 *                  where only the strip that comes in at an edge is drawn. A cell's palette, one of 8, is its light, so the
 *                  light changes by writing names and no dot. NBG1 is the game's panel. The VDP1 draws the characters only:
 *                  the CPU takes each frame out of its CL2 through the light's table, cuts it by the walls in front of it
 *                  and leaves it in the VDP1's memory. In the 640-dot modes the frame buffer has 8 bits a dot (ST-013-R3
 *                  Table 4.2), so a sprite has the first palette's colours and its light goes in its dots.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 *
 *    //? The light is the distance to the hero alone, not what the walls let through, and there is no game logic: what is
 *    measured here is the picture.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <janus.h>
#include <cd-block.h>
#include <cpu/job.h>
#include <dbgio.h>
#include <dram-cart.h>
#include <fs/cd/cdfs.h>
#include <mm/lwram.h>
#include <plane_banks.h>

#include "sci.h"

#define CACHED			0x1FFFFFFFUL
#define UNCACHED		0x20000000UL

#define VIEW_WIDTH		640
#define VIEW_HEIGHT		320
#define SCREEN_HEIGHT		448
#define PANEL_ROW		40
#define PANEL_COLUMNS		80
#define PANEL_ROWS		16

/* The map's place in the plane: a tile's box is 64x32 dots, and these keep every place positive. */
#define ORIGIN_X		1664
#define ORIGIN_Y		192
#define BLOCK_WIDTH		32
#define STRIP_HEIGHT		16
#define PARTS_AHEAD		5	/* 44 in the 12 fields a column takes, and some to spare */
#define PIECE_HIGH		5	/* pairs of blocks, one over the other */
#define PIECE_BLOCKS		10

/* The ring, in strips of 32 dots across and of 16 down, and in cells. */
#define RING_COLUMNS		22
#define RING_ROWS		22
#define RING_WIDTH		(RING_COLUMNS * BLOCK_WIDTH)
#define RING_HEIGHT		(RING_ROWS * STRIP_HEIGHT)
#define RING_CELLS_X		(RING_WIDTH / 8)
#define RING_CELLS_Y		(RING_HEIGHT / 8)

/* VDP2 VRAM: the ring in A0 and A1, both planes' names in B0, the panel's cells in B1. */
#define CELL_SIZE		64
#define RING_VRAM		VDP2_VRAM_ADDR(0, 0)
#define NAMES_VRAM		VDP2_VRAM_ADDR(2, 0)
#define PANEL_NAMES_VRAM	VDP2_VRAM_ADDR(2, 0x8000)
#define PANEL_VRAM		VDP2_VRAM_ADDR(3, 0)
#define CLEAR_VRAM		(PANEL_VRAM + (PANEL_COLUMNS * PANEL_ROWS * CELL_SIZE))
#define BACK_VRAM		VDP2_VRAM_ADDR(3, 0x1FFFE)
#define PAGE_CELLS		64
#define PAGE_NAMES		(PAGE_CELLS * PAGE_CELLS)
/* A name of two words (ST-058-R2 section 4.6): the palette in bits 22 to 16, of which 256 colours take the high three. */
#define NAME_LEVEL		20

#define CORNER_NONE		4
#define LEVELS			8
#define LEVEL_DARK		(LEVELS - 1)
#define COLOURS			256
#define LIGHT_RADIUS		10
/* All the names in one field. In 4 fields of 6 rows it was worse: 21.6 ms in all against 12.3, and twice the late fields
 * (notes/third-run.sci against second-run.sci). */
#define LIGHT_FIELDS		1
#define LIGHT_ROWS		RING_ROWS
/* The tiles' levels, with room around the map for the view's corners. */
#define LEVEL_MARGIN		40
#define LEVEL_STRIDE		160
#define LEVEL_LINES		136

#define FIELDS_STEP		24	/* a tile: 8 ticks of the game's 20 a second */
#define FIELDS_TICK		3
#define ACTORS_MAX		256
#define SHOWN_MAX		24
#define SPRITE_ROOM		6400	/* the largest box is 6,160 dots */
#define COMMANDS		(SHOWN_MAX + 3)
#define FILL_LIMIT		65

/* CMDCTRL and CMDPMOD (ST-013-R3, chapters 5 and 6): 256 colours from a bank, and 255 a colour and not an end code. */
#define CTRL_SYSTEM_CLIP	0x0009
#define CTRL_LOCAL		0x000A
#define CTRL_END		0x8000
#define MODE_SPRITE		0x00A0

#define PRIORITY_MAP		2
#define PRIORITY_SPRITES	3
#define PRIORITY_PANEL		4

#ifndef SLAVE_DRAWS
#define SLAVE_DRAWS		1	/* 0: the master alone, to compare */
#endif

#define PHASE_FIELDS		480
#define WARM_FIELDS		24	/* every character's first picture is in these */
#define PHASES			2
#define DRAW_SAMPLE		64	/* a field in so many is given to timing the VDP1 */

typedef struct scene {
	uint32_t magic, width, height, pieces, blocks, steps, open;
	uint32_t palettes, lights, micros, grid, offsets, data, walk, floor, panel;
} scene_t;

typedef struct frame {
	uint32_t data;
	uint16_t size;
	uint8_t x, bottom, w, h;
	uint8_t none[2];
} frame_t;

typedef struct animation {
	uint32_t width, count;
	frame_t frames[];
} animation_t;

typedef struct actor {
	int16_t x, y;		/* the tile */
	int32_t left, top;	/* its box in the plane */
	uint8_t kind, direction, frame, phase;
	int8_t slot;		/* its two places in the VDP1's memory, or -1 */
	uint8_t side;
	uint8_t w, h;
	int16_t draw_x, draw_y;	/* its picture's corner from left and top */
} actor_t;

typedef struct figure {
	const char *name;
	uint32_t sum, count, worst;
} figure_t;

enum { FIGURE_STRIPS, FIGURE_LIGHT, FIGURE_SPRITES, FIGURE_LIST, FIGURE_TOTAL, FIGURE_DRAW, FIGURE_DECODE, FIGURE_CUT, FIGURE_LOAD, FIGURES };

static const uint8_t _steps[8][2] = { { 1, 1 }, { 0, 1 }, { 255, 1 }, { 255, 0 }, { 255, 255 }, { 0, 255 }, { 1, 255 }, { 1, 0 } };

static const scene_t *_scene;
static const uint8_t *_data;
static const uint8_t *_animations;
static uint16_t *_micros;
static uint16_t *_grid;
static uint32_t *_offsets;
static uint8_t _lights[LEVELS][COLOURS];
static uint8_t _levels[LEVEL_LINES][LEVEL_STRIDE];
static uint8_t _falloff[LIGHT_RADIUS + 1][LIGHT_RADIUS + 1];
static uint8_t _cell_corner[4][8];

static uint8_t _strip[BLOCK_WIDTH * STRIP_HEIGHT] __aligned(16);
static uint8_t _pictures[2][SPRITE_ROOM] __aligned(16);	/* one each CPU */
static uint32_t _parts[RING_ROWS][RING_COLUMNS];	/* the map's part each one of the ring has */
static uint32_t _hurries;

static int32_t _column, _row;	/* the ring's first strips */
static int32_t _camera_x, _camera_y;
static int32_t _light_x, _light_y;

static actor_t _actors[ACTORS_MAX];
static uint32_t _actor_count;
static actor_t *_shown[SHOWN_MAX];
static uint32_t _shown_count, _shown_worst, _shown_sum, _shown_fields, _left_out;
static bool _slots[SHOWN_MAX];

typedef struct draw {
	const actor_t *actor;
	const animation_t *animation;
	const frame_t *frame;
	const uint8_t *table;
	uint32_t to;
} draw_t;

static draw_t _draws[SHOWN_MAX];
static uint32_t _draw_count;
static uint32_t _characters;
static uint32_t _dots_sum;

static vdp1_cmdt_t _list[COMMANDS] __aligned(32);
static volatile uint32_t _fields;

static figure_t _figures[FIGURES];
static uint32_t _histogram[8];

static void
_field_count(void *work __unused)
{
	_fields++;
}

static void
_figure_add(uint32_t which, cpu_perf_t *time)
{
	figure_t * const figure = &_figures[which];
	const uint32_t us = cpu_perf_us_get(time);

	figure->sum += us;
	figure->count++;
	figure->worst = (us > figure->worst) ? us : figure->worst;
}

static inline void
_time_begin(cpu_perf_t *time)
{
	cpu_perf_clear(time);
	cpu_perf_start(time);
}

static inline void
_time_end(cpu_perf_t *time, uint32_t which)
{
	cpu_perf_stop(time);
	_figure_add(which, time);
}

static uint32_t
_file_read(const char *name, void *to)
{
	cdfs_path_entry_t entry;

	if ((cdfs_path_find(name, &entry) != 0) ||
	    (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)to | UNCACHED), entry.size) != 0)) {
		printf("%s: not read\n", name);
		abort();
	}
	cpu_cache_purge();
	return entry.size;
}

static uint32_t
_file_size(const char *name)
{
	cdfs_path_entry_t entry;

	return (cdfs_path_find(name, &entry) == 0) ? entry.size : 0;
}

/* A triangle's row i from the bottom: 2 to 32 dots and back. */
static inline uint32_t
_triangle_width(uint32_t i)
{
	return (i < 16) ? (2 * (i + 1)) : (2 * (31 - i));
}

/* A block over a strip 32 dots wide at `to`, its top row at `top`, which may be outside. */
static void
_block_draw(uint8_t *to, uint32_t pitch, int32_t height, int32_t top, uint32_t value)
{
	const uint8_t *from = &_data[_offsets[value & 0xFFF]];
	const uint32_t kind = value >> 12;
	int32_t y = top + 31;
	uint8_t *line = to + (y * (int32_t)pitch);
	uint32_t i = 0;

	if (kind == 1) {
		for (; (i < 32) && (y >= 0); i++, y--, line -= pitch) {
			uint32_t x = 0;

			while (x < 32) {
				const uint32_t run = *from++;

				if (run >= 0x80) {
					x += 256 - run;
				} else if (y < height) {
					uint8_t *dot = &line[x];

					x += run;
					for (uint32_t n = run; n != 0; n--) {
						*dot++ = *from++;
					}
				} else {
					x += run;
					from += run;
				}
			}
		}
		return;
	}
	if (kind != 0) {
		const uint32_t rows = (kind < 4) ? 31 : 16;
		const bool left = (kind & 1) == 0;

		for (; (i < rows) && (y >= 0); i++, y--, line -= pitch) {
			const uint32_t width = _triangle_width(i);

			if (y < height) {
				uint16_t *dot = (uint16_t *)&line[left ? (32 - width) : 0];
				const uint16_t *source = (const uint16_t *)from;

				for (uint32_t n = width / 2; n != 0; n--) {
					*dot++ = *source++;
				}
			}
			from += width;
		}
		if (kind < 4) {
			return;
		}
	}
	for (; (i < 32) && (y >= 0); i++, y--, line -= pitch, from += 32) {
		if (y < height) {
			uint32_t * const dot = (uint32_t *)line;
			const uint32_t * const source = (const uint32_t *)from;

			dot[0] = source[0];
			dot[1] = source[1];
			dot[2] = source[2];
			dot[3] = source[3];
			dot[4] = source[4];
			dot[5] = source[5];
			dot[6] = source[6];
			dot[7] = source[7];
		}
	}
}

/* The blocks of a strip's column `column` at the tiles' sum `sum`: every sum has one tile there, its left half or its right one. */
static inline const uint16_t *
_blocks_at(int32_t column, int32_t sum)
{
	int32_t across = column - (ORIGIN_X / BLOCK_WIDTH);
	const uint32_t half = (uint32_t)(sum - across) & 1;

	across -= (int32_t)half;

	const int32_t x = (sum + across) >> 1, y = (sum - across) >> 1;

	if ((x < 0) || (y < 0) || (x >= (int32_t)_scene->width) || (y >= (int32_t)_scene->height)) {
		return NULL;
	}
	return &_micros[(_grid[(y * (int32_t)_scene->width) + x] * PIECE_BLOCKS) + half];
}

/* What there is in 32 dots across from `column` and `height` down from `first`. */
static void
_strip_column_draw(uint8_t *to, uint32_t pitch, int32_t column, int32_t first, int32_t height)
{
	const int32_t from = ((first - ORIGIN_Y - 31) + 15) >> 4;
	const int32_t end = ((first + height - 1 - ORIGIN_Y) + ((PIECE_HIGH - 1) * 32)) >> 4;

	for (int32_t sum = from; sum <= end; sum++) {
		const uint16_t *blocks = _blocks_at(column, sum);

		if (blocks == NULL) {
			continue;
		}

		int32_t top = (sum * 16) + ORIGIN_Y - first;

		for (uint32_t high = 0; high < PIECE_HIGH; high++, blocks += 2, top -= 32) {
			if ((*blocks != 0) && (top < height) && (top > -32)) {
				_block_draw(to, pitch, height, top, *blocks);
			}
		}
	}
}

static inline volatile uint32_t *
_name_at(int32_t x, int32_t y)
{
	return (volatile uint32_t *)NAMES_VRAM + (((x >> 6) & 1) * PAGE_NAMES) + ((y & 63) * PAGE_CELLS) + (x & 63);
}

/* The names of the cells from (x0, y0) to before (x1, y1), with their light. A tile's box is 8x4 cells, the planes' pages and the ring
 * are whole boxes, and a box has the levels of 5 tiles at most: its own and the four its corners are of. */
static void
_names_write(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
	for (int32_t by = y0 >> 2; by <= ((y1 - 1) >> 2); by++) {
		const int32_t down = by - (ORIGIN_Y / 32);
		const int32_t top = ((by * 4) < y0) ? (y0 & 3) : 0, bottom = (((by * 4) + 4) > y1) ? (((y1 - 1) & 3) + 1) : 4;
		const uint32_t line = (((uint32_t)by % (RING_CELLS_Y / 4)) * 4 * RING_CELLS_X);

		for (int32_t bx = x0 >> 3; bx <= ((x1 - 1) >> 3); bx++) {
			const int32_t across = bx - (ORIGIN_X / 64);
			const uint8_t * const level = &(&_levels[LEVEL_MARGIN][LEVEL_MARGIN])[((down - across) * LEVEL_STRIDE) + down + across];
			const int32_t left = ((bx * 8) < x0) ? (x0 & 7) : 0, right = (((bx * 8) + 8) > x1) ? (((x1 - 1) & 7) + 1) : 8;
			const uint32_t cell = line + (((uint32_t)bx % (RING_CELLS_X / 8)) * 8);
			volatile uint32_t * const names = _name_at(bx * 8, by * 4);
			const uint32_t own = ((uint32_t)level[0] << NAME_LEVEL) | (cell * 2);
			uint32_t corners[4];

			corners[0] = ((uint32_t)level[-1] << NAME_LEVEL) | (cell * 2);
			corners[1] = ((uint32_t)level[-LEVEL_STRIDE] << NAME_LEVEL) | (cell * 2);
			corners[2] = ((uint32_t)level[LEVEL_STRIDE] << NAME_LEVEL) | (cell * 2);
			corners[3] = ((uint32_t)level[1] << NAME_LEVEL) | (cell * 2);
			for (int32_t y = top; y < bottom; y++) {
				volatile uint32_t *name = &names[(y * PAGE_CELLS) + left];
				const uint8_t *corner = &_cell_corner[y][left];
				uint32_t number = (uint32_t)(((y * RING_CELLS_X) + left) * 2);

				for (int32_t x = left; x < right; x++, number += 2) {
					const uint32_t which = *corner++;

					*name++ = ((which == CORNER_NONE) ? own : corners[which]) + number;
				}
			}
		}
	}
}

/* The dots of a strip, 32 bytes a row at `pitch`, to its cells. */
static inline void
_cell_write(uint32_t x, uint32_t y, const uint8_t *from, uint32_t pitch)
{
	volatile uint32_t *to = (volatile uint32_t *)(RING_VRAM + ((((y % RING_CELLS_Y) * RING_CELLS_X) + (x % RING_CELLS_X)) * CELL_SIZE));

	for (uint32_t n = 8; n != 0; n--, from += pitch) {
		*to++ = ((const uint32_t *)from)[0];
		*to++ = ((const uint32_t *)from)[1];
	}
}

/* A part of the ring: 32 dots across and 16 down. */
static void
_part_draw(int32_t column, int32_t row)
{
	memset(_strip, 0, sizeof(_strip));
	_strip_column_draw(_strip, BLOCK_WIDTH, column, row * STRIP_HEIGHT, STRIP_HEIGHT);
	for (uint32_t y = 0; y < 2; y++) {
		for (uint32_t x = 0; x < 4; x++) {
			_cell_write((uint32_t)(column * 4) + x, (uint32_t)(row * 2) + y, &_strip[(y * 8 * BLOCK_WIDTH) + (x * 8)], BLOCK_WIDTH);
		}
	}
	_names_write(column * 4, row * 2, (column * 4) + 4, (row * 2) + 2);
}

/* The ring has a column and a row of parts more than the view: they are the ones ahead, by the way the view goes, and are drawn a few
 * a field before anybody sees them. A part of the view that isn't there is drawn at once. Gives how many were drawn. */
static uint32_t
_ring_move(void)
{
	static int32_t last_x, last_y;
	static bool right = true, below = true;
	const int32_t column = _camera_x / BLOCK_WIDTH, row = _camera_y / STRIP_HEIGHT;
	const int32_t end_column = (_camera_x + VIEW_WIDTH - 1) / BLOCK_WIDTH, end_row = (_camera_y + VIEW_HEIGHT - 1) / STRIP_HEIGHT;
	uint32_t drawn = 0, ahead = 0;

	right = (_camera_x == last_x) ? right : (_camera_x > last_x);
	below = (_camera_y == last_y) ? below : (_camera_y > last_y);
	last_x = _camera_x;
	last_y = _camera_y;
	_column = right ? column : (column - 1);
	_row = below ? row : (row - 1);
	for (int32_t y = _row; y < (_row + RING_ROWS); y++) {
		uint32_t * const parts = _parts[(uint32_t)y % RING_ROWS];
		const bool row_seen = (y >= row) && (y <= end_row);
		uint32_t place = (uint32_t)_column % RING_COLUMNS;

		for (int32_t x = _column; x < (_column + RING_COLUMNS); x++) {
			const uint32_t want = ((uint32_t)x << 16) | (uint32_t)y;

			if (parts[place] != want) {
				const bool seen = row_seen && (x >= column) && (x <= end_column);

				if (seen || (ahead < PARTS_AHEAD)) {
					ahead += seen ? 0 : 1;
					_hurries += seen ? 1 : 0;
					parts[place] = want;
					_part_draw(x, y);
					drawn++;
				}
			}
			place = (place == (RING_COLUMNS - 1)) ? 0 : (place + 1);
		}
	}
	return drawn;
}

static void
_light_put(int32_t x, int32_t y, bool on)
{
	for (int32_t dy = -LIGHT_RADIUS; dy <= LIGHT_RADIUS; dy++) {
		uint8_t *line = &_levels[LEVEL_MARGIN + y + dy][LEVEL_MARGIN + x - LIGHT_RADIUS];
		const uint8_t * const falloff = _falloff[abs(dy)];

		for (int32_t dx = -LIGHT_RADIUS; dx <= LIGHT_RADIUS; dx++) {
			*line++ = on ? falloff[abs(dx)] : LEVEL_DARK;
		}
	}
}

/* The names of a part of the ring, `part` 0 to LIGHT_FIELDS - 1. The rows are the map's, so that the
 * ring may move meanwhile: what comes in has the new light already. */
static void
_light_write(uint32_t part)
{
	static int32_t start;

	start = (part == 0) ? _row : start;

	const int32_t from = start + ((int32_t)part * LIGHT_ROWS), end = from + LIGHT_ROWS;
	const int32_t first = (from > _row) ? from : _row, last = (end < (_row + RING_ROWS)) ? end : (_row + RING_ROWS);

	if (first < last) {
		_names_write(_column * 4, first * 2, (_column + RING_COLUMNS) * 4, last * 2);
	}
}

static void
_light_move(int32_t x, int32_t y)
{
	_light_put(_light_x, _light_y, false);
	_light_put(x, y, true);
	_light_x = x;
	_light_y = y;
}

/* A CL2 frame's dots through a table: transparent runs go over the ends of the rows, which go up. */
static void
_frame_decode(uint8_t *picture, const uint8_t *from, const frame_t *frame, uint32_t width, const uint8_t *table)
{
	const uint8_t * const end = from + frame->size;
	const uint32_t pitch = frame->w;
	uint8_t *line = picture + ((int32_t)(frame->h - 1 + frame->bottom) * (int32_t)pitch) - frame->x;
	uint8_t *dot = line;
	uint32_t left = width;

	while (from < end) {
		uint32_t run = *from++;

		if (run < 0x80) {
			while (run >= left) {
				run -= left;
				line -= pitch;
				dot = line;
				left = width;
			}
			dot += run;
			left -= run;
			continue;
		}
		run = 256 - run;

		const bool fill = run > FILL_LIMIT;

		run = fill ? (run - FILL_LIMIT) : run;
		while (run != 0) {
			uint32_t n = (run < left) ? run : left;

			run -= n;
			left -= n;
			if (fill) {
				const uint8_t colour = table[*from];

				for (; n != 0; n--) {
					*dot++ = colour;
				}
			} else {
				for (; n != 0; n--) {
					*dot++ = table[*from++];
				}
			}
			if (left == 0) {
				line -= pitch;
				dot = line;
				left = width;
			}
		}
		from += fill ? 1 : 0;
	}
}

static inline void
_span_clear(uint8_t *line, int32_t width, int32_t x, int32_t end)
{
	x = (x < 0) ? 0 : x;
	end = (end > width) ? width : end;
	for (; x < end; x++) {
		line[x] = 0;
	}
}

/* Takes a block's dots away from the picture, w x h; the block's corner is at (x, y) of it. */
static void
_block_cut(uint8_t *picture, int32_t w, int32_t h, int32_t x, int32_t y, uint32_t value)
{
	const uint8_t *from = &_data[_offsets[value & 0xFFF]];
	const uint32_t kind = value >> 12;

	y += 31;
	for (uint32_t i = 0; (i < 32) && (y >= 0); i++, y--) {
		uint8_t * const line = &picture[y * w];
		const bool in = y < h;

		if (kind == 1) {
			for (int32_t at = 0; at < 32;) {
				const int32_t run = *from++;

				if (run >= 0x80) {
					at += 256 - run;
				} else {
					if (in) {
						_span_clear(line, w, x + at, x + at + run);
					}
					at += run;
					from += run;
				}
			}
		} else if (in) {
			const int32_t width = ((kind == 0) || ((kind >= 4) && (i >= 16))) ? 32 : (int32_t)_triangle_width(i);
			const int32_t at = ((kind & 1) == 0) ? (32 - width) : 0;

			_span_clear(line, w, x + at, x + at + width);
		}
	}
}

/* The walls in front of an actor's picture. */
static void
_walls_cut(uint8_t *picture, const actor_t *actor)
{
	const int32_t left = actor->left + actor->draw_x, top = actor->top + actor->draw_y;
	const int32_t bottom = top + actor->h;
	const int32_t end = (bottom - 1 - ORIGIN_Y + ((PIECE_HIGH - 1) * 32)) >> 4;

	for (int32_t column = left >> 5; column <= ((left + actor->w - 1) >> 5); column++) {
		for (int32_t sum = actor->x + actor->y + 1; sum <= end; sum++) {
			const uint16_t *blocks = _blocks_at(column, sum);

			if (blocks == NULL) {
				continue;
			}

			int32_t y = (sum * 16) + ORIGIN_Y;

			for (uint32_t high = 0; high < PIECE_HIGH; high++, blocks += 2, y -= 32) {
				/* The bottom pair's triangles and what grows on them are the floor. */
				if ((*blocks == 0) || ((high == 0) && ((uint32_t)((*blocks >> 12) - 1) < 3)) || (y >= bottom) || ((y + 32) <= top)) {
					continue;
				}
				_block_cut(picture, actor->w, actor->h, (column * BLOCK_WIDTH) - left, y - top, *blocks);
			}
		}
	}
}

/* A picture to make; the master fills it in, and either CPU makes it. */
static void
_draw_add(actor_t *actor, uint32_t level)
{
	const animation_t * const animation = (const animation_t *)(_animations + ((const uint32_t *)_animations)[1 + actor->kind]);
	const frame_t * const frame = &animation->frames[(actor->direction * animation->count) + actor->frame];

	actor->w = frame->w;
	actor->h = frame->h;
	actor->draw_x = (int16_t)(frame->x - ((int32_t)(animation->width - 64) / 2));
	actor->draw_y = (int16_t)(32 - frame->bottom - frame->h);
	actor->side ^= 1;
	_draws[_draw_count++] = (draw_t){ .actor = actor, .animation = animation, .frame = frame, .table = _lights[level],
	    .to = _characters + ((((uint32_t)actor->slot * 2) + actor->side) * SPRITE_ROOM) };
	_dots_sum += (uint32_t)frame->w * frame->h;
}

static void
_draw_make(const draw_t *draw, uint8_t *picture, bool timed)
{
	const uint32_t size = (uint32_t)draw->frame->w * draw->frame->h;
	cpu_perf_t time;

	if (timed) {
		_time_begin(&time);
	}
	memset(picture, 0, size);
	_frame_decode(picture, (const uint8_t *)draw->animation + draw->frame->data, draw->frame, draw->animation->width, draw->table);
	if (timed) {
		_time_end(&time, FIGURE_DECODE);
		_time_begin(&time);
	}
	_walls_cut(picture, draw->actor);
	if (timed) {
		_time_end(&time, FIGURE_CUT);
		_time_begin(&time);
	}

	volatile uint32_t *to = (volatile uint32_t *)draw->to;
	const uint32_t *from = (const uint32_t *)picture;

	for (uint32_t n = size / 4; n != 0; n--) {
		*to++ = *from++;
	}
	if (timed) {
		_time_end(&time, FIGURE_LOAD);
	}
}

/* The slave's: every other one. What the master wrote is in the memory, but the slave's cache may have what was there before. */
static void
_draws_slave(void *work __unused)
{
	cpu_cache_purge();
	for (uint32_t i = 1; i < _draw_count; i += 2) {
		_draw_make(&_draws[i], _pictures[1], false);
	}
}

static void
_draws_make(void)
{
#if SLAVE_DRAWS
	static const cpu_job_t job = { .run = _draws_slave, .where = CPU_JOB_SLAVE };
	const cpu_job_id_t id = (_draw_count > 1) ? cpu_jobs_post(&job) : CPU_JOB_NONE;
#endif

	for (uint32_t i = 0; i < _draw_count; i += (SLAVE_DRAWS != 0) ? 2 : 1) {
		_draw_make(&_draws[i], _pictures[0], true);
	}
#if SLAVE_DRAWS
	if (id != CPU_JOB_NONE) {
		cpu_jobs_job_wait(id);
	}
#endif
}

static uint32_t
_level_at(int32_t x, int32_t y)
{
	return _levels[LEVEL_MARGIN + y][LEVEL_MARGIN + x];
}

/* The ones in the view, and a new picture for a third of them each field: the game has 20 a second. */
static void
_actors_update(uint32_t field)
{
	_shown_count = 0;
	_draw_count = 0;
	for (uint32_t i = 0; i < _actor_count; i++) {
		actor_t * const actor = &_actors[i];
		const int32_t x = actor->left - _camera_x, y = actor->top - _camera_y;
		const uint32_t level = _level_at(actor->x, actor->y);
		const bool seen = (x > -96) && (x < (VIEW_WIDTH + 32)) && (y > -32) && (y < (VIEW_HEIGHT + 96)) && (level < LEVEL_DARK);

		if (!seen || (_shown_count == SHOWN_MAX)) {
			_left_out += seen ? 1 : 0;
			if (actor->slot >= 0) {
				_slots[actor->slot] = false;
				actor->slot = -1;
			}
			continue;
		}

		const bool fresh = actor->slot < 0;

		if (fresh) {
			int8_t slot = 0;

			while ((slot < SHOWN_MAX) && _slots[slot]) {
				slot++;
			}
			if (slot == SHOWN_MAX) {
				continue;	/* one that leaves this field gives it back for the next */
			}
			_slots[slot] = true;
			actor->slot = slot;
		}
		if (fresh || (((field + actor->phase) % FIELDS_TICK) == 0)) {
			const animation_t * const animation = (const animation_t *)(_animations + ((const uint32_t *)_animations)[1 + actor->kind]);

			actor->frame = (uint8_t)(((actor->frame + 1U) >= animation->count) ? 0 : (actor->frame + 1U));
			_draw_add(actor, level);
		}

		/* From the back to the front. */
		uint32_t place = _shown_count++;

		while ((place > 0) && ((_shown[place - 1]->x + _shown[place - 1]->y) > (actor->x + actor->y))) {
			_shown[place] = _shown[place - 1];
			place--;
		}
		_shown[place] = actor;
	}
	_draws_make();
	_shown_worst = (_shown_count > _shown_worst) ? _shown_count : _shown_worst;
	_shown_sum += _shown_count;
	_shown_fields++;
}

static uint32_t
_list_make(void)
{
	vdp1_cmdt_t *command = &_list[2];

	for (uint32_t i = 0; i < _shown_count; i++, command++) {
		const actor_t * const actor = _shown[i];

		memset(command, 0, sizeof(*command));
		command->cmd_pmod = MODE_SPRITE;
		command->cmd_srca = (uint16_t)(((_characters & 0x7FFFF) + ((((uint32_t)actor->slot * 2) + actor->side) * SPRITE_ROOM)) / 8);
		command->cmd_size = (uint16_t)(((uint32_t)(actor->w / 8) << 8) | actor->h);
		command->cmd_xa = (int16_t)(actor->left + actor->draw_x - _camera_x);
		command->cmd_ya = (int16_t)(actor->top + actor->draw_y - _camera_y);
	}
	memset(command, 0, sizeof(*command));
	command->cmd_ctrl = CTRL_END;
	return _shown_count + 3;
}

static void
_actor_place(actor_t *actor, int32_t x, int32_t y)
{
	actor->x = (int16_t)x;
	actor->y = (int16_t)y;
	actor->left = ((x - y) * 32) + ORIGIN_X;
	actor->top = ((x + y) * 16) + ORIGIN_Y;
}

/* A character in every `apart` tiles or so, and the hero first. */
static void
_actors_make(uint32_t apart)
{
	const uint8_t * const open = (const uint8_t *)_scene + _scene->floor;

	memset(_slots, 0, sizeof(_slots));
	_actors[0].slot = -1;
	_actors[0].kind = 0;
	_actor_count = 1;
	for (uint32_t i = 0; (i < _scene->open) && (_actor_count < ACTORS_MAX); i++) {
		const uint32_t x = open[i * 2], y = open[(i * 2) + 1];

		if ((((x * 7) + (y * 13)) % apart) != 0) {
			continue;
		}

		actor_t * const actor = &_actors[_actor_count];

		_actor_place(actor, (int32_t)x, (int32_t)y);
		actor->kind = (uint8_t)(1 + (_actor_count % 7));
		actor->direction = (uint8_t)((x + y) & 7);
		actor->phase = (uint8_t)(_actor_count % FIELDS_TICK);
		actor->frame = (uint8_t)(_actor_count % 5);
		actor->slot = -1;
		_actor_count++;
	}
}

static void
_text_put(uint32_t column, uint32_t row, const char *text)
{
	const uint8_t * const font = dbgio_font_default_get()->cg;

	for (; *text != 0; text++, column++) {
		volatile uint32_t *to = (volatile uint32_t *)(PANEL_VRAM + (((row * PANEL_COLUMNS) + column) * CELL_SIZE));

		for (uint32_t y = 0; y < 8; y++) {
			const uint32_t bits = font[((uint32_t)*text * 8) + y];

			for (uint32_t half = 0; half < 2; half++) {
				uint32_t dots = 0;

				for (uint32_t x = 0; x < 4; x++) {
					dots = (dots << 8) | ((((bits >> ((half * 4) + x)) & 1) != 0) ? 0xFF : 0x3F);
				}
				*to++ = dots;
			}
		}
	}
}

static void
_plane_set(vdp2_scrn_t screen, uint32_t names, uint32_t cells, uint8_t priority)
{
	const vdp2_scrn_cell_format_t format = {
		.scroll_screen = screen,
		.ccc = VDP2_SCRN_CCC_PALETTE_256,
		.char_size = VDP2_SCRN_CHAR_SIZE_1X1,
		.pnd_size = 2,
		.aux_mode = VDP2_SCRN_AUX_MODE_0,
		.plane_size = VDP2_SCRN_PLANE_SIZE_2X1,
		.cpd_base = cells,
		.palette_base = VDP2_CRAM_ADDR(0)
	};
	const vdp2_scrn_normal_map_t map = { .plane_a = names, .plane_b = names, .plane_c = names, .plane_d = names };

	vdp2_scrn_cell_format_set(&format, &map);
	vdp2_scrn_priority_set(screen, priority);
	vdp2_scrn_scroll_x_set(screen, 0);
	vdp2_scrn_scroll_y_set(screen, 0);
}

static void
_screens_init(void)
{
	plane_banks_screens_t screens;
	plane_banks_plan_t plan;

	memset(&screens, 0, sizeof(screens));
	screens.hires = true;
	screens.vcs_bank = PLANE_BANKS_NONE;
	for (uint32_t i = 0; i < 2; i++) {
		screens.nbg[i] = (plane_banks_screen_t){ .on = true, .colours = PLANE_BANKS_COLOURS_256, .reduction = 1, .pn_size = 0x8000,
		    .cg_size = (i == 0) ? (RING_CELLS_X * RING_CELLS_Y * CELL_SIZE) : (((PANEL_COLUMNS * PANEL_ROWS) + 1) * CELL_SIZE),
		    .pn_bank = 2, .cg_bank = (i == 0) ? 0 : 3 };
	}

	const plane_banks_fail_t fail = plane_banks_set(&screens, &plan);

	if (fail.lack != PLANE_BANKS_FED) {
		printf("the banks' plan: %d, screen %d\n", fail.lack, fail.which);
		abort();
	}
	printf("cycles %08lX %08lX %08lX %08lX\n", (unsigned long)plan.cycp.pt[0].raw, (unsigned long)plan.cycp.pt[1].raw,
	    (unsigned long)plan.cycp.pt[2].raw, (unsigned long)plan.cycp.pt[3].raw);
	vdp2_cram_mode_set(VDP2_CRAM_MODE_1);

	const uint16_t * const palettes = (const uint16_t *)((const uint8_t *)_scene + _scene->palettes);

	for (uint32_t i = 0; i < (LEVELS * COLOURS); i++) {
		((volatile uint16_t *)VDP2_CRAM_ADDR(0))[i] = palettes[i];
	}
	for (uint32_t i = 0; i < (0x20000 / 4); i++) {
		((volatile uint32_t *)PANEL_VRAM)[i] = 0;
	}

	const uint32_t *panel = (const uint32_t *)((const uint8_t *)_scene + _scene->panel);

	for (uint32_t i = 0; i < ((PANEL_COLUMNS * PANEL_ROWS * CELL_SIZE) / 4); i++) {
		((volatile uint32_t *)PANEL_VRAM)[i] = panel[i];
	}

	volatile uint32_t * const names = (volatile uint32_t *)PANEL_NAMES_VRAM;

	for (uint32_t i = 0; i < (PAGE_NAMES * 2); i++) {
		names[i] = (CLEAR_VRAM & 0x7FFFF) / 32;
	}
	for (uint32_t y = 0; y < PANEL_ROWS; y++) {
		for (uint32_t x = 0; x < PANEL_COLUMNS; x++) {
			names[((x >> 6) * PAGE_NAMES) + ((PANEL_ROW + y) * PAGE_CELLS) + (x & 63)] =
			    ((PANEL_VRAM & 0x7FFFF) + (((y * PANEL_COLUMNS) + x) * CELL_SIZE)) / 32;
		}
	}
	_plane_set(VDP2_SCRN_NBG0, NAMES_VRAM, RING_VRAM, PRIORITY_MAP);
	_plane_set(VDP2_SCRN_NBG1, PANEL_NAMES_VRAM, PANEL_VRAM, PRIORITY_PANEL);
	for (uint32_t i = 0; i < 8; i++) {
		vdp2_sprite_priority_set((vdp2_sprite_register_t)i, PRIORITY_SPRITES);
	}

	vdp1_env_t env;
	vdp1_vram_partitions_t vram;

	vdp1_env_default_init(&env);
	env.bpp = VDP1_ENV_BPP_8;
	env.color_mode = VDP1_ENV_COLOR_MODE_PALETTE;
	/* Eight bits of colour, the top one also the priority register's number (ST-058-R2 section 9.1). */
	env.sprite_type = 0xC;
	env.erase_color = RGB1555(0, 0, 0, 0);
	env.erase_points[0] = (int16_vec2_t){ .x = 0, .y = 0 };
	env.erase_points[1] = (int16_vec2_t){ .x = VIEW_WIDTH - 1, .y = SCREEN_HEIGHT - 1 };
	vdp1_env_set(&env);
	vdp1_vram_partitions_set(COMMANDS, SHOWN_MAX * 2 * SPRITE_ROOM, 0, 0);
	vdp1_vram_partitions_get(&vram);
	_characters = (uint32_t)vram.texture_base;
	memset(_list, 0, sizeof(_list));
	_list[0].cmd_ctrl = CTRL_SYSTEM_CLIP;
	_list[0].cmd_xc = VIEW_WIDTH - 1;
	_list[0].cmd_yc = VIEW_HEIGHT - 1;
	_list[1].cmd_ctrl = CTRL_LOCAL;
	vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0 | VDP2_SCRN_DISPTP_NBG1);
}

static void
_tables_make(void)
{
	/* The cells of a tile's box, 8x4: the diamond, and the four tiles its corners are of. */
	for (int32_t y = 0; y < 4; y++) {
		for (int32_t x = 0; x < 8; x++) {
			const int32_t across = (x * 8) + 4 - 32, down = ((y * 8) + 4 - 16) * 2;

			if ((abs(across) + abs(down)) <= 32) {
				_cell_corner[y][x] = CORNER_NONE;
			} else if (down < 0) {
				_cell_corner[y][x] = (across < 0) ? 0 : 1;
			} else {
				_cell_corner[y][x] = (across < 0) ? 2 : 3;
			}
		}
	}
	for (uint32_t y = 0; y <= LIGHT_RADIUS; y++) {
		for (uint32_t x = 0; x <= LIGHT_RADIUS; x++) {
			uint32_t level = 0;

			/* The level is 8 radiuses' parts: level <= 8 d / R. */
			while ((level < LEVEL_DARK) && (((level + 1) * (level + 1) * LIGHT_RADIUS * LIGHT_RADIUS) <= (64 * ((x * x) + (y * y))))) {
				level++;
			}
			_falloff[y][x] = (uint8_t)level;
		}
	}
	memset(_levels, LEVEL_DARK, sizeof(_levels));
}

static void
_scene_load(void)
{
	uint8_t * const scene = lwram_malloc((_file_size("SCENE.BIN") + 2047) & ~2047U);

	dram_cart_init();
	if ((scene == NULL) || (dram_cart_id_get() != DRAM_CART_ID_4MIB)) {
		printf("no room, or no 4 MB cartridge\n");
		abort();
	}
	(void)_file_read("SCENE.BIN", scene);
	_scene = (const scene_t *)scene;
	_animations = (const uint8_t *)((uintptr_t)dram_cart_area_get() & CACHED);
	(void)_file_read("ANIM.BIN", (void *)_animations);

	const uint32_t micros = _scene->pieces * PIECE_BLOCKS * 2, grid = _scene->width * _scene->height * 2, offsets = (_scene->blocks + 1) * 4;

	_micros = malloc(micros);
	_grid = malloc(grid);
	_offsets = malloc(offsets);
	memcpy(_micros, scene + _scene->micros, micros);
	memcpy(_grid, scene + _scene->grid, grid);
	memcpy(_offsets, scene + _scene->offsets, offsets);
	memcpy(_lights, scene + _scene->lights, sizeof(_lights));
	_data = scene + _scene->data;
}

/* 32 KB of each memory through an empty cache: what the art's place costs, and whether the emulator charges it. */
static void
_memories_time(void)
{
	static uint32_t high[8192];
	const uint32_t * const from[3] = { high, (const uint32_t *)_data, (const uint32_t *)_animations };
	static const char * const names[3] = { "high", "low", "cartridge" };

	for (uint32_t i = 0; i < 3; i++) {
		const volatile uint32_t *word = from[i];
		cpu_perf_t time;

		cpu_cache_purge();
		_time_begin(&time);
		for (uint32_t n = 8192 / 4; n != 0; n--, word += 4) {
			(void)word[0];
			(void)word[1];
			(void)word[2];
			(void)word[3];
		}
		cpu_perf_stop(&time);
		printf("32 KB of %s: %lu us\n", names[i], (unsigned long)cpu_perf_us_get(&time));
	}
}

static uint32_t
_direction_of(int32_t dx, int32_t dy)
{
	uint32_t direction = 0;

	while ((direction < 7) && (((int8_t)_steps[direction][0] != dx) || ((int8_t)_steps[direction][1] != dy))) {
		direction++;
	}
	return direction;
}

static void
_figures_say(uint32_t phase)
{
	static const char * const names[FIGURES] = { "strips", "light", "sprites", "list", "total", "vdp1", "decode", "cut", "load" };

	printf("phase %lu: characters mean %lu.%lu worst %lu, left out %lu, dots a field %lu\n", (unsigned long)phase,
	    (unsigned long)(_shown_sum / _shown_fields), (unsigned long)(((_shown_sum * 10) / _shown_fields) % 10), (unsigned long)_shown_worst,
	    (unsigned long)_left_out, (unsigned long)(_dots_sum / _shown_fields));
	for (uint32_t i = 0; i < FIGURES; i++) {
		const figure_t * const figure = &_figures[i];

		printf("%s: %lu times, mean %lu us, worst %lu us\n", names[i], (unsigned long)figure->count,
		    (unsigned long)((figure->count != 0) ? (figure->sum / figure->count) : 0), (unsigned long)figure->worst);
	}
	printf("parts drawn late: %lu\n", (unsigned long)_hurries);
	printf("fields by total, 2 ms each:");
	for (uint32_t i = 0; i < 8; i++) {
		printf(" %lu", (unsigned long)_histogram[i]);
	}
	printf("\n");
}

void
user_init(void)
{
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_DOUBLE, VDP2_TVMD_HORZ_HIRESO_A, VDP2_TVMD_VERT_224);
	vdp2_scrn_back_color_set(BACK_VRAM, RGB1555(1, 0, 0, 0));
	vdp2_tvmd_display_set();
}

void
main(void)
{
	sci_fast();
	cpu_perf_init();
	cpu_jobs_init();
	_scene_load();
	_memories_time();
	_tables_make();
	_screens_init();
	vdp_sync_vblank_in_after_set(_field_count, NULL);

	const uint8_t * const walk = (const uint8_t *)_scene + _scene->walk;
	uint32_t step = 0;

	for (uint32_t phase = 0;; phase++) {
		char text[48];
		uint32_t late = 0;

		_actors_make((phase == 0) ? 23 : 7);
		memset(_figures, 0, sizeof(_figures));
		memset(_histogram, 0, sizeof(_histogram));
		_shown_sum = _shown_fields = _shown_worst = _left_out = _dots_sum = 0;

		for (uint32_t field = 0; field < (WARM_FIELDS + PHASE_FIELDS); field++) {
			if (field == WARM_FIELDS) {
				memset(_figures, 0, sizeof(_figures));
				memset(_histogram, 0, sizeof(_histogram));
				_shown_sum = _shown_fields = _shown_worst = _left_out = _dots_sum = 0;
				late = _fields;
				_hurries = 0;
			}
			const uint8_t * const from = &walk[(step % _scene->steps) * 2], * const to = &walk[((step + 1) % _scene->steps) * 2];
			const uint32_t part = field % FIELDS_STEP;
			const int32_t dx = to[0] - from[0], dy = to[1] - from[1];
			cpu_perf_t total, one;

			_time_begin(&total);

			/* The hero, and the view with it in the middle. */
			_actor_place(&_actors[0], from[0], from[1]);
			_actors[0].left += ((dx - dy) * 32 * (int32_t)part) / FIELDS_STEP;
			_actors[0].top += ((dx + dy) * 16 * (int32_t)part) / FIELDS_STEP;
			_actors[0].direction = (uint8_t)_direction_of(dx, dy);
			_camera_x = _actors[0].left + 32 - (VIEW_WIDTH / 2);
			_camera_y = _actors[0].top + 16 - (VIEW_HEIGHT / 2);
			if (((dx + dy) > 0) && (part > 0)) {
				_actors[0].x = to[0];
				_actors[0].y = to[1];
			}

			if ((phase == 0) && (field == 0)) {
				_light_x = from[0];
				_light_y = from[1];
				_light_put(_light_x, _light_y, true);
				(void)_ring_move();
				_hurries = 0;
				_time_begin(&total);
				late = _fields;
			}

			_time_begin(&one);
			if (_ring_move() != 0) {
				_time_end(&one, FIGURE_STRIPS);
			}
			if ((part >= (FIELDS_STEP / 2)) && (part < ((FIELDS_STEP / 2) + LIGHT_FIELDS))) {
				_time_begin(&one);
				if (part == (FIELDS_STEP / 2)) {
					_light_move(to[0], to[1]);
				}
				_light_write(part - (FIELDS_STEP / 2));
				_time_end(&one, FIGURE_LIGHT);
			}
			_time_begin(&one);
			_actors_update(field);
			_time_end(&one, FIGURE_SPRITES);
			_time_begin(&one);

			const uint32_t count = _list_make();

			_time_end(&one, FIGURE_LIST);
			vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, FIX16(0) + ((_camera_x & 1023) << 16));
			vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, FIX16(0) + ((_camera_y & 511) << 16));
			_time_end(&total, FIGURE_TOTAL);

			const uint32_t place = cpu_perf_us_get(&total) / 2000;

			_histogram[(place < 8) ? place : 7]++;

			(void)vdp1_sync_draw_wait((uint16_t)count);
			vdp1_sync_cmdt_put(_list, (uint16_t)count, 0);
			vdp1_sync_render();
			vdp1_sync();
			vdp2_sync();
			vdp1_sync_wait();
			vdp2_sync_wait();

			if (part == (FIELDS_STEP - 1)) {
				step++;
			}
			if ((field % DRAW_SAMPLE) == (DRAW_SAMPLE - 1)) {
				/* From the change of the frame buffers, which starts the drawing, to its end. */
				vdp2_tvmd_vblank_in_next_wait(1);
				while (vdp1_transfer_status_get().cef != 0) {
				}
				_time_begin(&one);
				while (vdp1_transfer_status_get().cef == 0) {
				}
				_time_end(&one, FIGURE_DRAW);
				late++;
				snprintf(text, sizeof(text), "CPU %5lu us  worst %5lu  VDP1 %5lu", (unsigned long)cpu_perf_us_get(&total),
				    (unsigned long)_figures[FIGURE_TOTAL].worst, (unsigned long)cpu_perf_us_get(&one));
				_text_put(23, 9, text);
				snprintf(text, sizeof(text), "characters %2lu  fields %5lu for %5lu", (unsigned long)_shown_count,
				    (unsigned long)(_fields - late), (unsigned long)(field + 1 - WARM_FIELDS));
				_text_put(23, 11, text);
			}
		}
		if (phase < PHASES) {
			_figures_say(phase);
			printf("fields passed %lu for %d%s\n", (unsigned long)(_fields - late), PHASE_FIELDS, (phase == (PHASES - 1)) ? "\nEND" : "");
		}
		for (uint32_t i = 0; i < _actor_count; i++) {
			_actors[i].slot = -1;
		}
		late = _fields;
	}
}
