/**
 *    Name:         view.c
 *    Description:  view.h's work. The floor and the walls are NBG0, 8x8 cells of 256 colours: a ring of 704x480 dots where only the
 *                  parts that come in at an edge are drawn. A cell's palette, one of 8, is its light, so a light changes by writing
 *                  names and no dot. The VDP1 draws what stands on the tiles, and the windows and the HUD over it: the two SH-2 take each
 *                  picture out of the cartridge, cut it by the walls in front and leave it in the VDP1's memory, where it stays
 *                  until it is another one. In the 640-dot modes the frame buffer has 8 bits a dot (ST-013-R3 Table 4.2), so a
 *                  sprite has the first palette's colours and its light goes in its dots.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 *
 *    The game blends the walls of the hero's room with what is behind them. Here every other dot of it is left (_block_cut): the walls
 *    are the VDP2's and a sprite's dots have no way to be under them.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <janus.h>
#include <cpu/job.h>
#include <dbgio.h>
#include <mm/lwram.h>
#include <plane_banks.h>

#include "ui.h"
#include "view.h"

#define UNCACHED		0x20000000UL

#define VIEW_WIDTH		640
#define VIEW_HEIGHT		448
#define SCREEN_HEIGHT		448
#define VIEW_MIDDLE		208	/* the hero's row: a little over the screen's middle, for the HUD is under it */

/* The map's place in the plane: a tile's box is 64x32 dots, and these keep every place positive. */
#define BOX_ACROSS		56	/* boxes from the plane's left to the tile (0, 0)'s */
#define BOX_DOWN		6
#define ORIGIN_X		(BOX_ACROSS * 64)
#define ORIGIN_Y		(BOX_DOWN * 32)
#define BLOCK_WIDTH		32
#define STRIP_HEIGHT		16
#define PARTS_AHEAD		5	/* 52 in the 12 frames a tile takes, and some to spare */
#define BLOCK_NUMBER		0xFFF

/* The ring, in parts of 32 dots across and 16 down, and in cells. */
#define RING_COLUMNS		22
#define RING_ROWS		30
#define RING_WIDTH		(RING_COLUMNS * BLOCK_WIDTH)
#define RING_HEIGHT		(RING_ROWS * STRIP_HEIGHT)
#define RING_CELLS_X		(RING_WIDTH / 8)
#define RING_CELLS_Y		(RING_HEIGHT / 8)
#define PART_NONE		0xFFFFFFFFUL

/* VDP2 VRAM: the ring in A0, A1 and the first 74 KB of B0, and its names in B1. It is the only plane: what is over the view is the VDP1's,
 * for a second one's cells would take the last timings the CPU has to write the light's names in (ST-058-R2 section 3.2). */
#define CELL_SIZE		64
#define RING_VRAM		VDP2_VRAM_ADDR(0, 0)
#define NAMES_VRAM		VDP2_VRAM_ADDR(3, 0)
#define BACK_VRAM		VDP2_VRAM_ADDR(3, 0x1FFFE)
#define PAGE_CELLS		64
#define PAGE_NAMES		(PAGE_CELLS * PAGE_CELLS)
/* A name of two words (ST-058-R2 section 4.6): the palette in bits 22 to 16, of which 256 colours take the high three. */
#define NAME_LEVEL		20

/* The VDP1's memory, in units of 1 KB: a picture takes the ones it needs. */
#define UNIT_SIZE		1024
#define UNITS			186	/* 137 at the most in a fight of level 2; the orbs took what there was from here to 212 */
#define UNIT_NONE		0xFFFF
#define PICTURE_ROOM		7424	/* every character's; a few objects are larger */
#define PICTURE_LARGE		12288	/* 104 x 111, the largest object's */
#define HELD_MAX		VIEW_THINGS
#define HELD_NONE		0xFF
#define COMMANDS		(VIEW_THINGS + 3)
/* The window over the view, a plane of 640 dots a line: a sprite's lines follow each other in the memory, so each line of it is one, or
 * two where it is wider than a sprite may be (504 dots, ST-013-R3 section 6.4). Behind the characters, and its list behind the view's. */
#define WINDOW_COMMANDS		((VIEW_WINDOW_HEIGHT * 2) + 2)
#define WINDOW_HALF		320
#define WINDOW_WIDEST		504
#define WINDOW_TOP		40	/* its first row on the screen, under the sections' line */
/* What goes over the view and the window, two planes of 640 dots a line: the sections' line at the top and the HUD at the bottom. Each is
 * two sprites, its halves, one after the other in the memory. */
#define TABS_TOP		16
#define HUD_TOP			380
#define HUD_COMMANDS		9	/* the line's two halves, the plane's six parts and the end; with the orbs they are fewer */
#define OVER_ROWS		(VIEW_WINDOW_HEIGHT + VIEW_TABS_HEIGHT + VIEW_HUD_HEIGHT)
#define ORB_SIZE		(VIEW_ORB_WIDTH * VIEW_ORB_HEIGHT)
#define ORB_LEFT		15	/* and the other one's right is as far from its side */
#define ORB_TOP			(SCREEN_HEIGHT - VIEW_ORB_HEIGHT)
#define ORB_GAP			8	/* between the spell and the belt */
#define HALF_WIDTH		320

/* CMDCTRL and CMDPMOD (ST-013-R3, chapters 5 and 6): 256 colours from a bank, and 255 a colour and not an end code. */
#define CTRL_SYSTEM_CLIP	0x0009
#define CTRL_LOCAL		0x000A
#define CTRL_END		0x8000
#define CTRL_SKIP_ASSIGN	0x5000	/* not drawn, and on to CMDLINK's */
#define MODE_SPRITE		0x00A0

#define PRIORITY_MAP		2
#define PRIORITY_SPRITES	3

#define FIELDS_FRAME		2

#define TILES_MAGIC		0x44544C31
#define SCREEN_MAGIC		0x44534332
#define CUT_MAGIC		0x44435554

/* The loading's picture: four sprites that end where the window does, over it and over characters that nobody has then. Its bar is the
 * original's (BarPos, interfac.cpp). */
#define CUT_WIDTH		320
#define CUT_HEIGHT		224
#define CUT_SIZE		(CUT_WIDTH * CUT_HEIGHT * 4)
#define CUT_BAR_X		53
#define CUT_BAR_WIDTH		534
#define CUT_BAR_HEIGHT		22
/* The next level's colours wait here for the picture to end, behind the names. */
#define COLOURS_VRAM		VDP2_VRAM_ADDR(3, 0x10000)

typedef struct tiles {
	uint32_t magic, pieces, blocks, micros, places, data;
	uint32_t high, specials;	/* pairs of blocks a piece has, one over the other; and the pieces after the common ones */
} tiles_t;

typedef struct cut {
	uint32_t magic;
	uint16_t bar, bar_colour;
	uint16_t colours[VIEW_COLOURS];
	uint32_t dots[CUT_SIZE / 4];
} cut_t;

typedef struct screen {
	uint32_t magic, palettes, lights, black;
} screen_t;

/* A picture in the VDP1's memory, and what it was made from. */
typedef struct held {
	const art_frame_t *frame;	/* NULL: nothing */
	const uint8_t *table;
	int16_t left, top;		/* its tile's box */
	int16_t draw_x, draw_y;		/* the picture's corner from there */
	uint16_t number, unit, change;
	uint8_t units, w, h;
	bool cut, seen;
} held_t;

typedef struct draw {
	const view_thing_t *thing;
	const held_t *held;
	bool done;
} draw_t;

view_figures_t view_figures;
volatile uint32_t view_fields;

static view_map_t _map;
static uint16_t *_seen;		/* the pieces as they were drawn, with their specials over them */
static bool _open[256];		/* the rooms' as the pictures were cut */
static bool _started;
static int32_t _high;		/* pairs of blocks a piece has */
static int32_t _specials_late;	/* the tiles' sums after its own that a special is drawn over */
static uint8_t *_moved;		/* the blocks in low work RAM, one after the other */
static uint16_t _change;	/* goes up when one is another */
static bool _map_moved;
static uint32_t _pieces, _specials;
static uint16_t *_micros;
static const uint8_t **_blocks;
static uint8_t _lights[VIEW_LEVELS][VIEW_COLOURS];

static uint8_t _strip[BLOCK_WIDTH * STRIP_HEIGHT] __aligned(16);
static uint8_t _pictures[2][PICTURE_ROOM] __aligned(16);	/* one each CPU */
static uint8_t *_large;
static uint32_t _parts[RING_ROWS][RING_COLUMNS];	/* the map's part each one of the ring has */
static uint8_t _keys[RING_ROWS][RING_COLUMNS];		/* and its light: its tile's level, and over it its corner's */
static uint8_t _corner[4][8];				/* by quarter of a tile's box: which of its cells are the corner's */

static int32_t _column, _row;	/* the ring's first parts */
static int32_t _camera_x, _camera_y;

static view_thing_t _things[VIEW_THINGS];
static uint8_t _sorted[VIEW_THINGS];
static uint32_t _thing_count;
static held_t _held[HELD_MAX];
static uint8_t _held_of[VIEW_NUMBERS];
static uint8_t _units[UNITS];
static uint32_t _units_used;
static struct { uint16_t unit; uint8_t units; } _retired[HELD_MAX * 2];
static uint32_t _retired_count;
static draw_t _draws[VIEW_THINGS];
static uint32_t _draw_count;
static volatile int32_t _ends[2] __aligned(16);	/* the draw each CPU is at, the slave from the first and the master from the last */
static uint32_t _characters;
static uint32_t _window_dots, _window_list, _tabs_dots, _hud_dots, _orb_dots, _hud_list;
static bool _cut_on, _map_hidden;
static uint32_t _cut_dots, _cut_bar, _cut_line;
static uint8_t _cut_colour;
static bool _window_on, _window_new, _tabs_on;
static view_hud_t _hud_on;
static int32_t _window_x, _window_y, _window_w, _window_h;

static vdp1_cmdt_t _list[COMMANDS] __aligned(32);
static uint32_t _shown;		/* the field the last list was taken at */

static void
_field_count(void *work __unused)
{
	view_fields++;
}

#ifdef LOGIC_QUIET
#define _time_begin(time)		((void)(time))
#define _time_end(time, which)	((void)(time))
#else
static inline void
_time_begin(cpu_perf_t *time)
{
	cpu_perf_clear(time);
	cpu_perf_start(time);
}

static void
_time_end(cpu_perf_t *time, view_figure_t which)
{
	cpu_perf_stop(time);

	const uint32_t us = cpu_perf_us_get(time);

	view_figures.times[which].sum += us;
	view_figures.times[which].count++;
	view_figures.times[which].worst = (us > view_figures.times[which].worst) ? us : view_figures.times[which].worst;
}
#endif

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
	const uint8_t *from = _blocks[value & BLOCK_NUMBER];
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

/* What a strip's column `column` has at the tiles' sum `sum`: every sum has one tile there, its left half or its right one. */
typedef struct tile {
	uint32_t place;			/* in the map's tables */
	uint32_t half;
} tile_t;

static inline bool
_tile_at(tile_t *tile, int32_t column, int32_t sum)
{
	int32_t across = column - (ORIGIN_X / BLOCK_WIDTH);
	const uint32_t half = (uint32_t)(sum - across) & 1;

	across -= (int32_t)half;

	const uint32_t x = (uint32_t)((sum + across) >> 1), y = (uint32_t)((sum - across) >> 1);

	tile->place = (x * VIEW_MAP) + y;
	tile->half = half;
	return (x < VIEW_MAP) && (y < VIEW_MAP);
}

static inline const uint16_t *
_piece_blocks(const tile_t *tile)
{
	const uint32_t piece = _map.pieces[tile->place];

	return (piece < _pieces) ? &_micros[(piece * (uint32_t)_high * 2) + tile->half] : NULL;
}

static inline const uint16_t *
_special_blocks(const tile_t *tile)
{
	const int32_t special = _map.specials[tile->place];

	return ((special > 0) && ((uint32_t)special <= _specials)) ? &_micros[((_pieces + (uint32_t)special - 1) * (uint32_t)_high * 2) + tile->half] : NULL;
}

/* A piece's blocks over a strip, its tile's box at `top`. */
static void
_piece_draw(uint8_t *to, uint32_t pitch, int32_t height, int32_t top, const uint16_t *blocks)
{
	for (int32_t high = 0; high < _high; high++, blocks += 2, top -= 32) {
		if ((*blocks != 0) && (top < height) && (top > -32)) {
			_block_draw(to, pitch, height, top, *blocks);
		}
	}
}

/* What there is in 32 dots across from `column` and `height` down from `first`. */
static void
_strip_column_draw(uint8_t *to, uint32_t pitch, int32_t column, int32_t first, int32_t height)
{
	const int32_t from = ((first - ORIGIN_Y - 31) + 15) >> 4;
	const int32_t end = ((first + height - 1 - ORIGIN_Y) + ((_high - 1) * 32)) >> 4;

	for (int32_t sum = from; sum <= (end + _specials_late); sum++) {
		const int32_t top = (sum * 16) + ORIGIN_Y - first;
		const uint16_t *blocks;
		tile_t tile;

		if (_tile_at(&tile, column, sum) && ((blocks = _piece_blocks(&tile)) != NULL)) {
			_piece_draw(to, pitch, height, top, blocks);
		}
		if (_tile_at(&tile, column, sum - _specials_late) && ((blocks = _special_blocks(&tile)) != NULL)) {
			_piece_draw(to, pitch, height, top - (_specials_late * 16), blocks);
		}
	}
}

static inline uint32_t
_level_at(int32_t x, int32_t y)
{
	return (((uint32_t)x < VIEW_MAP) && ((uint32_t)y < VIEW_MAP)) ? VIEW_LEVEL(_map.light[(x * VIEW_MAP) + y]) : VIEW_DARK;
}

/* A part is a quarter of a tile's box, 8x4 cells: its cells are the tile's or the one's its corner is of. */
static inline uint32_t
_key_at(int32_t column, int32_t row)
{
	const int32_t across = (column >> 1) - BOX_ACROSS, down = (row >> 1) - BOX_DOWN;
	const int32_t x = down + across, y = down - across;
	uint32_t corner;

	if ((row & 1) == 0) {
		corner = ((column & 1) == 0) ? _level_at(x - 1, y) : _level_at(x, y - 1);
	} else {
		corner = ((column & 1) == 0) ? _level_at(x, y + 1) : _level_at(x + 1, y);
	}
	return _level_at(x, y) | (corner << 4);
}

/* A part's names, with their light. */
static void
_part_names(int32_t column, int32_t row, uint32_t key)
{
	const uint32_t x = (uint32_t)column * 4, y = (uint32_t)row * 2;
	const uint32_t place_x = (uint32_t)column % RING_COLUMNS, place_y = (uint32_t)row % RING_ROWS;
	uint32_t number = ((place_y * 2 * RING_CELLS_X) + (place_x * 4)) * 2;
	const uint32_t own = (key & 0xF) << NAME_LEVEL, other = (key >> 4) << NAME_LEVEL;
	const uint8_t *corner = _corner[((row & 1) * 2) + (column & 1)];
	volatile uint32_t *name = (volatile uint32_t *)NAMES_VRAM + (((x >> 6) & 1) * PAGE_NAMES) + ((y & 63) * PAGE_CELLS) + (x & 63);

	for (uint32_t line = 2; line != 0; line--) {
		name[0] = (number + 0) | ((corner[0] != 0) ? other : own);
		name[1] = (number + 2) | ((corner[1] != 0) ? other : own);
		name[2] = (number + 4) | ((corner[2] != 0) ? other : own);
		name[3] = (number + 6) | ((corner[3] != 0) ? other : own);
		number += RING_CELLS_X * 2;
		corner += 4;
		name += PAGE_CELLS;
	}
	_keys[place_y][place_x] = (uint8_t)key;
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
	_part_names(column, row, _key_at(column, row));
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
					VIEW_COUNT(view_figures.parts_late += seen ? 1 : 0);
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

/* The names of the parts whose light is another, a tile's box at a time: its four quarters have its own level and one corner's each. */
static void
_light_move(void)
{
	uint32_t written = 0;

	const uint32_t first = (uint32_t)(_column & ~1) % RING_COLUMNS;
	uint32_t box_y = (uint32_t)(_row & ~1) % RING_ROWS;

	/* The ring has whole boxes, so a box's quarters are never at its two ends; and no division in the loop, which is a call. */
	for (int32_t by = _row >> 1; by <= ((_row + RING_ROWS - 1) >> 1); by++, box_y = (box_y == (RING_ROWS - 2)) ? 0 : (box_y + 2)) {
		uint32_t box_x = first;

		for (int32_t bx = _column >> 1; bx <= ((_column + RING_COLUMNS - 1) >> 1); bx++, box_x = (box_x == (RING_COLUMNS - 2)) ? 0 : (box_x + 2)) {
			const int32_t across = bx - BOX_ACROSS, down = by - BOX_DOWN;
			const int32_t x = down + across, y = down - across;
			uint32_t own = VIEW_DARK, corners[4] = { VIEW_DARK, VIEW_DARK, VIEW_DARK, VIEW_DARK };

			if (((uint32_t)(x - 1) < (VIEW_MAP - 2)) && ((uint32_t)(y - 1) < (VIEW_MAP - 2))) {
				const uint8_t * const light = &_map.light[(x * VIEW_MAP) + y];

				own = VIEW_LEVEL(light[0]);
				corners[0] = VIEW_LEVEL(light[-VIEW_MAP]);
				corners[1] = VIEW_LEVEL(light[-1]);
				corners[2] = VIEW_LEVEL(light[1]);
				corners[3] = VIEW_LEVEL(light[VIEW_MAP]);
			}
			for (int32_t i = 0; i < 4; i++) {
				const int32_t column = (bx * 2) + (i & 1), row = (by * 2) + (i >> 1);
				const uint32_t key = own | (corners[i] << 4);
				const uint32_t place_x = box_x + (uint32_t)(i & 1), place_y = box_y + (uint32_t)(i >> 1);

				/* A part the ring doesn't have there isn't that part: it takes its light when it is drawn. */
				if ((_keys[place_y][place_x] != key) && (_parts[place_y][place_x] == (((uint32_t)column << 16) | (uint32_t)row))) {
					_part_names(column, row, key);
					written++;
				}
			}
		}
	}
	VIEW_COUNT(view_figures.names += written);
}

/* A tile's piece and what is over it, in one number: there are fewer than 2048 pieces and 32 specials. */
static inline uint32_t
_seen_make(uint32_t place)
{
	return _map.pieces[place] | ((uint32_t)_map.specials[place] << 11);
}

/* The pieces that touch the ring against the ones it was drawn with: a door that opens is another piece. */
static void
_pieces_check(void)
{
	const int32_t over = (_high - 1) * 2;	/* the parts a piece goes up from its box's top; and it goes 2 down */
	bool changed = false;

	for (int32_t sum = _row - (BOX_DOWN * 2) - 1; sum < (_row - (BOX_DOWN * 2) + RING_ROWS + over); sum++) {
		int32_t across = _column - (BOX_ACROSS * 2) - 1;

		across += (sum - across) & 1;
		for (; across < (_column - (BOX_ACROSS * 2) + RING_COLUMNS); across += 2) {
			const uint32_t x = (uint32_t)((sum + across) >> 1), y = (uint32_t)((sum - across) >> 1);
			const uint32_t place = (x * VIEW_MAP) + y;

			if ((x >= VIEW_MAP) || (y >= VIEW_MAP) || (_seen[place] == (uint16_t)_seen_make(place))) {
				continue;
			}
			_seen[place] = (uint16_t)_seen_make(place);
			changed = true;
			for (int32_t row = sum + (BOX_DOWN * 2) - over; row < (sum + (BOX_DOWN * 2) + 2); row++) {
				for (int32_t column = across + (BOX_ACROSS * 2); column < (across + (BOX_ACROSS * 2) + 2); column++) {
					if ((row >= 0) && (column >= 0)) {
						uint32_t * const part = &_parts[(uint32_t)row % RING_ROWS][(uint32_t)column % RING_COLUMNS];

						*part = (*part == (((uint32_t)column << 16) | (uint32_t)row)) ? PART_NONE : *part;
					}
				}
			}
		}
	}
	if (memcmp(_open, _map.rooms_open, sizeof(_open)) != 0) {
		memcpy(_open, _map.rooms_open, sizeof(_open));
		changed = true;
	}
	_change += changed ? 1 : 0;
}

/* Dots from x on, all or every other one. */
static inline void
_span_clear(uint8_t *line, int32_t width, int32_t x, int32_t end, int32_t step)
{
	x = (x < 0) ? (x & (step - 1)) : x;
	end = (end > width) ? width : end;
	for (; x < end; x += step) {
		line[x] = 0;
	}
}

/* Takes a block's dots away from the picture, w x h; the block's corner is at (x, y) of it. `odd` is NULL, or for a wall that is seen
 * through which dots go on the picture's first row: the others go on the next. */
static void
_block_cut(uint8_t *picture, int32_t w, int32_t h, int32_t x, int32_t y, uint32_t value, const int32_t *odd)
{
	const uint8_t *from = _blocks[value & BLOCK_NUMBER];
	const uint32_t kind = value >> 12;
	const int32_t step = (odd != NULL) ? 2 : 1;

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
						_span_clear(line, w, x + at + ((odd != NULL) ? ((x + at + y + *odd) & 1) : 0), x + at + run, step);
					}
					at += run;
					from += run;
				}
			}
		} else if (in) {
			const int32_t width = ((kind == 0) || ((kind >= 4) && (i >= 16))) ? 32 : (int32_t)_triangle_width(i);
			const int32_t at = ((kind & 1) == 0) ? (32 - width) : 0;

			_span_clear(line, w, x + at + ((odd != NULL) ? ((x + at + y + *odd) & 1) : 0), x + at + width, step);
		}
	}
}

/* The walls in front of a picture of w x h at (left, top) of the plane, of something on the tile (x, y): taken away from it, or with
 * no picture only whether there is any. */
static bool
_walls_cut(uint8_t *picture, const view_thing_t *thing, int32_t left, int32_t top, int32_t w, int32_t h)
{
	const int32_t bottom = top + h, own = thing->x + thing->y;
	const int32_t end = (bottom - 1 - ORIGIN_Y + ((_high - 1) * 32)) >> 4;
	const int32_t odd = (left + top) & 1;

	for (int32_t column = left >> 5; column <= ((left + w - 1) >> 5); column++) {
		/* A special covers what is on its own tile too. */
		for (int32_t sum = own - _specials_late; sum <= end; sum++) {
			tile_t tile;

			if (!_tile_at(&tile, column, sum)) {
				continue;
			}

			const uint16_t * const both[2] = { (sum > own) ? _piece_blocks(&tile) : NULL, _special_blocks(&tile) };

			for (uint32_t which = 0; which < 2; which++) {
				const uint16_t *blocks = both[which];
				int32_t y = (sum * 16) + ORIGIN_Y;

				if (blocks == NULL) {
					continue;
				}

				/* An arch is seen through by its room alone; a wall, if its piece is one of those that are. */
				const bool through = _map.rooms_open[(uint8_t)_map.rooms[tile.place]] &&
				    ((which == 1) || ((_map.properties[_map.pieces[tile.place]] & _map.property_open) != 0));

				for (int32_t high = 0; high < _high; high++, blocks += 2, y -= 32) {
					/* The bottom pair's triangles and what grows on them are the floor. */
					if ((*blocks == 0) || ((which == 0) && (high == 0) && ((uint32_t)((*blocks >> 12) - 1) < 3)) || (y >= bottom) ||
					    ((y + 32) <= top)) {
						continue;
					}
					if (picture == NULL) {
						return true;
					}
					_block_cut(picture, w, h, (column * BLOCK_WIDTH) - left, y - top, *blocks, through ? &odd : NULL);
				}
			}
		}
	}
	return false;
}

static uint32_t
_units_take(uint32_t count)
{
	static uint32_t next;
	uint32_t at = next, run = 0;

	for (uint32_t tries = UNITS + count; tries != 0; tries--) {
		if (at == UNITS) {
			at = run = 0;
		}
		run = (_units[at] == 0) ? (run + 1) : 0;
		at++;
		if (run == count) {
			memset(&_units[at - count], 1, count);
			next = at;
			_units_used += count;
			VIEW_COUNT(view_figures.units_worst = (_units_used > view_figures.units_worst) ? _units_used : view_figures.units_worst);
			return at - count;
		}
	}
	return UNIT_NONE;
}

/* The last list still shows the picture: its units are free when the next one has been taken. */
static void
_held_retire(held_t *held)
{
	_retired[_retired_count].unit = held->unit;
	_retired[_retired_count++].units = held->units;
	held->frame = NULL;
}

static void
_retired_free(void)
{
	for (uint32_t i = 0; i < _retired_count; i++) {
		memset(&_units[_retired[i].unit], 0, _retired[i].units);
		_units_used -= _retired[i].units;
	}
	_retired_count = 0;
}

static held_t *
_held_get(const view_thing_t *thing)
{
	const uint32_t which = _held_of[thing->number];

	if ((which != HELD_NONE) && (_held[which].frame != NULL) && (_held[which].number == thing->number)) {
		return &_held[which];
	}
	for (uint32_t i = 0; i < HELD_MAX; i++) {
		if ((_held[i].frame == NULL) && !_held[i].seen) {
			_held[i].number = thing->number;
			_held_of[thing->number] = (uint8_t)i;
			return &_held[i];
		}
	}
	return NULL;
}

/* Which things' pictures are to be made: the ones that are new, that changed, or that a wall cuts in another place. */
static void
_things_place(void)
{
	uint32_t shown = 0;

	_draw_count = 0;
	for (uint32_t i = 0; i < _thing_count; i++) {
		const view_thing_t * const thing = &_things[i];
		const art_frame_t * const frame = thing->frame;
		held_t * const held = _held_get(thing);

		if (held == NULL) {
			VIEW_COUNT(view_figures.no_room++);
			continue;
		}

		const bool moved = (held->left != thing->left) || (held->top != thing->top) || (held->change != _change);
		const bool same = (held->frame == frame) && (held->table == thing->table);
		const int32_t draw_x = frame->x - ((int32_t)(thing->animation->width - 64) / 2), draw_y = 32 - frame->bottom - frame->h;
		bool cut = held->cut;

		if (!same || moved) {
			cut = _walls_cut(NULL, thing, thing->left + draw_x, thing->top + draw_y, frame->w, frame->h);
		}
		if (!same || (moved && (cut || held->cut))) {
			const uint32_t units = (((uint32_t)frame->w * frame->h) + UNIT_SIZE - 1) / UNIT_SIZE;
			const uint32_t unit = _units_take(units);

			if (unit == UNIT_NONE) {
				/* The old picture, if there is one, for a frame more. */
				VIEW_COUNT(view_figures.no_room++);
				if (held->frame == NULL) {
					continue;
				}
			} else {
				if (held->frame != NULL) {
					_held_retire(held);
				}
				held->frame = frame;
				held->table = thing->table;
				held->unit = (uint16_t)unit;
				held->units = (uint8_t)units;
				held->w = frame->w;
				held->h = frame->h;
				held->draw_x = (int16_t)draw_x;
				held->draw_y = (int16_t)draw_y;
				held->cut = cut;
				_draws[_draw_count++] = (draw_t){ .thing = thing, .held = held, .done = false };
				VIEW_COUNT(view_figures.dots += (uint32_t)frame->w * frame->h);
			}
		}
		held->left = thing->left;
		held->top = thing->top;
		held->change = _change;
		held->seen = true;

		/* From the back to the front. */
		uint32_t place = shown++;

		while ((place > 0) && (_things[_sorted[place - 1]].order > thing->order)) {
			_sorted[place] = _sorted[place - 1];
			place--;
		}
		_sorted[place] = (uint8_t)i;
	}
	for (uint32_t i = 0; i < HELD_MAX; i++) {
		if (!_held[i].seen && (_held[i].frame != NULL)) {
			_held_retire(&_held[i]);
		}
		_held[i].seen = false;
	}
	VIEW_COUNT(view_figures.things += shown);
	VIEW_COUNT(view_figures.things_worst = (shown > view_figures.things_worst) ? shown : view_figures.things_worst);
	VIEW_COUNT(view_figures.pictures += _draw_count);
	VIEW_COUNT(view_figures.pictures_worst = (_draw_count > view_figures.pictures_worst) ? _draw_count : view_figures.pictures_worst);
	_thing_count = shown;
}

static void
_draw_make(draw_t *draw, uint8_t *picture, bool timed)
{
	const view_thing_t * const thing = draw->thing;
	const held_t * const held = draw->held;
	const uint32_t size = (uint32_t)thing->frame->w * thing->frame->h;
	cpu_perf_t time;

	if (timed) {
		_time_begin(&time);
	}
	memset(picture, 0, size);
	art_decode(picture, thing->art, thing->frame, thing->table);
	if (timed) {
		_time_end(&time, VIEW_DECODE);
		_time_begin(&time);
	}
	if (held->cut) {
		(void)_walls_cut(picture, thing, thing->left + held->draw_x, thing->top + held->draw_y, held->w, held->h);
	}
	if (timed) {
		_time_end(&time, VIEW_CUT);
		_time_begin(&time);
	}

	volatile uint32_t *to = (volatile uint32_t *)(_characters + ((uint32_t)held->unit * UNIT_SIZE));
	const uint32_t *from = (const uint32_t *)picture;

	for (uint32_t n = size / 8; n != 0; n--) {
		*to++ = *from++;
		*to++ = *from++;
	}
	*(volatile bool *)((uintptr_t)&draw->done | UNCACHED) = true;
	if (timed) {
		_time_end(&time, VIEW_LOAD);
	}
}

static inline volatile int32_t *
_end_of(uint32_t cpu)
{
	return (volatile int32_t *)((uintptr_t)&_ends[cpu] | UNCACHED);
}

static inline bool
_is_large(const draw_t *draw)
{
	return ((uint32_t)draw->held->w * draw->held->h) > PICTURE_ROOM;
}

/* The slave's, from the first on until it meets the master, which goes from the last back. What the master wrote is in the memory, but
 * the slave's cache may have what was there before. */
static void
_draws_slave(void *work __unused)
{
	cpu_cache_purge();
	for (int32_t i = 0; i < (int32_t)_draw_count; i++) {
		*_end_of(0) = i;
		if (*_end_of(1) <= i) {
			return;
		}
		if (!_is_large(&_draws[i])) {
			_draw_make(&_draws[i], _pictures[1], false);
		}
	}
}

/* Each says where it is before it looks where the other is, so none is made twice at once; one that both left is made at the end,
 * and the large ones, which only the master has room for. */
static void
_draws_master(void)
{
	for (int32_t i = (int32_t)_draw_count - 1; i >= 0; i--) {
		*_end_of(1) = i;
		if (*_end_of(0) >= i) {
			return;
		}
		if (!_is_large(&_draws[i])) {
			_draw_make(&_draws[i], _pictures[0], true);
		}
	}
}

static void
_draws_rest(void)
{
	for (uint32_t i = 0; i < _draw_count; i++) {
		if (!*(volatile bool *)((uintptr_t)&_draws[i].done | UNCACHED)) {
			_draw_make(&_draws[i], _is_large(&_draws[i]) ? _large : _pictures[0], true);
		}
	}
}

/* The view's list goes on in the window's, or in what is over both. */
static uint32_t
_list_end(uint32_t count)
{
	vdp1_cmdt_t * const command = &_list[count - 1];

	command->cmd_ctrl = _cut_on ? CTRL_END : CTRL_SKIP_ASSIGN;
	command->cmd_link = (uint16_t)(((_window_on ? _window_list : _hud_list) & 0x7FFFF) / 8);
	return count;
}

static uint32_t
_list_make(void)
{
	vdp1_cmdt_t *command = &_list[2];

	for (uint32_t i = 0; i < _thing_count; i++, command++) {
		const view_thing_t * const thing = &_things[_sorted[i]];
		const held_t * const held = &_held[_held_of[thing->number]];

		command->cmd_pmod = MODE_SPRITE;
		command->cmd_ctrl = 0;
		command->cmd_srca = (uint16_t)(((_characters & 0x7FFFF) + ((uint32_t)held->unit * UNIT_SIZE)) / 8);
		command->cmd_size = (uint16_t)(((uint32_t)(held->w / 8) << 8) | held->h);
		command->cmd_xa = (int16_t)(thing->left + held->draw_x - _camera_x);
		command->cmd_ya = (int16_t)(thing->top + held->draw_y - _camera_y);
	}
	return _list_end(_thing_count + 3);
}

static volatile uint16_t *
_window_command(volatile uint16_t *to, uint16_t ctrl, uint32_t source, int32_t w, int32_t h, int32_t x, int32_t y)
{
	to[0] = ctrl;
	to[1] = (uint16_t)((_hud_list & 0x7FFFF) / 8);
	to[2] = MODE_SPRITE;
	to[3] = 0;
	to[4] = (uint16_t)((source & 0x7FFFF) / 8);
	to[5] = (uint16_t)(((uint32_t)(w / 8) << 8) | (uint32_t)h);
	to[6] = (uint16_t)x;
	to[7] = (uint16_t)y;
	return to + 16;
}

/* The HUD's plane is kept in the parts that it has, each a sprite with its own dots, in cells of 8 x 8: so the VDP1 draws none of what is
 * empty between them, and any of them goes anywhere. They cover what game/ui.cpp draws; a cell in none of them isn't shown. */
typedef struct {
	uint8_t x, y, w, h;
} hud_part_t;

enum { PART_SPELL, PART_BELT, PART_INFO, PART_LIFE, PART_MANA, PART_HINT, PARTS };

static const hud_part_t _hud_parts[PARTS] = {
	[PART_SPELL] = { 7, 0, 7, 7 },
	[PART_BELT] = { 14, 3, 30, 4 },
	[PART_INFO] = { 44, 0, 29, 7 },
	[PART_LIFE] = { 2, 0, 5, 7 },
	[PART_MANA] = { 73, 0, 5, 7 },
	[PART_HINT] = { 14, 0, 30, 3 }
};

/* Where the part's dots begin: one after another in the plane's memory, which they never fill. */
static uint32_t
_part_dots(uint32_t part)
{
	uint32_t at = _hud_dots;

	for (uint32_t i = 0; i < part; i++) {
		at += (uint32_t)_hud_parts[i].w * _hud_parts[i].h * 64;
	}
	return at;
}

/* The place of a cell of the plane and its line's length in `pitch`; 0, it has none. */
static uint32_t
_part_cell(uint32_t column, uint32_t row, uint32_t *pitch)
{
	for (uint32_t i = 0; i < PARTS; i++) {
		const uint32_t x = column - _hud_parts[i].x, y = row - _hud_parts[i].y;

		if ((x < _hud_parts[i].w) && (y < _hud_parts[i].h)) {
			*pitch = (uint32_t)_hud_parts[i].w * 8;
			return _part_dots(i) + (y * 8 * *pitch) + (x * 8);
		}
	}
	return 0;
}

static volatile uint16_t *
_part_put(volatile uint16_t *to, uint32_t part, int32_t x, int32_t y)
{
	return _window_command(to, 0, _part_dots(part), _hud_parts[part].w * 8, _hud_parts[part].h * 8, x, y);
}

/* The orbs at the sides, the spell and the belt in the middle between them, and the words over the belt. */
static volatile uint16_t *
_orbs_make(volatile uint16_t *to)
{
	static const ui_box spell = UI_SPELL_BOX, belt = UI_BELT_BOX, info = UI_INFO_BOX;
	const int32_t left = (VIEW_WIDTH - (spell.w + ORB_GAP + belt.w)) / 2, belt_left = left + spell.w + ORB_GAP;

	to = _part_put(to, PART_SPELL, left, HUD_TOP);
	to = _part_put(to, PART_BELT, belt_left - (belt.x - (_hud_parts[PART_BELT].x * 8)), HUD_TOP + (_hud_parts[PART_BELT].y * 8));
	if (_hud_on == VIEW_HUD_ORBS) {
		to = _part_put(to, PART_INFO, belt_left + ((belt.w - info.w) / 2), HUD_TOP + belt.y - info.h - 2);
	}
	to = _window_command(to, 0, _orb_dots, VIEW_ORB_WIDTH, VIEW_ORB_HEIGHT, ORB_LEFT, ORB_TOP);
	return _window_command(to, 0, _orb_dots + ORB_SIZE, VIEW_ORB_WIDTH, VIEW_ORB_HEIGHT, VIEW_WIDTH - ORB_LEFT - VIEW_ORB_WIDTH, ORB_TOP);
}

/* What is over the view and the window. */
static void
_over_make(void)
{
	volatile uint16_t *to = (volatile uint16_t *)_hud_list;

	for (int32_t half = 0; half < 2; half++) {
		if (_tabs_on) {
			to = _window_command(to, 0, _tabs_dots + (uint32_t)(half * HALF_WIDTH * VIEW_TABS_HEIGHT), HALF_WIDTH, VIEW_TABS_HEIGHT,
			    half * HALF_WIDTH, TABS_TOP);
		}
	}
	if (_hud_on == VIEW_HUD_PLANE) {
		for (uint32_t i = 0; i < PARTS; i++) {
			to = _part_put(to, i, _hud_parts[i].x * 8, HUD_TOP + (_hud_parts[i].y * 8));
		}
	} else if (_hud_on >= VIEW_HUD_ORBS) {
		to = _orbs_make(to);
	}
	(void)_window_command(to, CTRL_END, 0, 0, 0, 0, 0);
}

/* The window's list, once for each place it has, and what is over it. The VDP1 isn't drawing. */
static void
_window_make(void)
{
	volatile uint16_t *to = (volatile uint16_t *)_window_list;

	_window_new = false;
	_window_on = _window_w > 0;
	_over_make();
	if (!_window_on) {
		return;
	}
	for (int32_t y = _window_y; y < (_window_y + _window_h); y++) {
		const uint32_t line = _window_dots + (uint32_t)(y * VIEW_WIDTH);

		if (_window_w <= WINDOW_WIDEST) {
			to = _window_command(to, 0, line + (uint32_t)_window_x, _window_w, 1, _window_x, WINDOW_TOP + y);
		} else {
			to = _window_command(to, 0, line, WINDOW_HALF, 1, 0, WINDOW_TOP + y);
			to = _window_command(to, 0, line + WINDOW_HALF, WINDOW_HALF, 1, WINDOW_HALF, WINDOW_TOP + y);
		}
	}
	(void)_window_command(to, CTRL_SKIP_ASSIGN, 0, 0, 0, 0, 0);
}

uint8_t *
view_window_dots(void)
{
	return (uint8_t *)_window_dots;
}

/* A character begins at each 32 bytes and its width is in eights (ST-013-R3 section 6.4): the place is rounded out. */
void
view_window_set(int32_t x, int32_t y, int32_t w, int32_t h)
{
	const int32_t right = (x + w + 31) & ~31;

	x = (w <= 0) ? 0 : (x & ~31);
	w = (w <= 0) ? 0 : (right - x);
	if ((x == _window_x) && (w == _window_w) && ((w == 0) || ((y == _window_y) && (h == _window_h)))) {
		return;
	}
	_window_x = x;
	_window_y = y;
	_window_w = w;
	_window_h = h;
	_window_new = true;
}

uint8_t *
view_orb_dots(uint32_t orb)
{
	return (uint8_t *)(_orb_dots + (orb * ORB_SIZE));
}

/* The 8 x 8 parts that are another, from a plane of 640 dots a line to its two halves. */
static void
_halves_put(uint32_t place, const uint8_t *dots, uint32_t rows, const uint32_t (*cells)[3])
{
	for (uint32_t row = 0; row < rows; row++) {
		for (uint32_t column = 0; column < (VIEW_WIDTH / 8); column++) {
			if (((cells[row][column >> 5] >> (column & 31)) & 1) == 0) {
				continue;
			}

			const uint32_t half = (column >= (HALF_WIDTH / 8)) ? 1 : 0;
			const uint32_t *from = (const uint32_t *)(dots + (row * 8 * VIEW_WIDTH) + (column * 8));
			volatile uint32_t *to = (volatile uint32_t *)(place + (((half * rows) + row) * 8 * HALF_WIDTH) + ((column * 8) - (half * HALF_WIDTH)));

			for (uint32_t y = 0; y < 8; y++, from += VIEW_WIDTH / 4, to += HALF_WIDTH / 4) {
				to[0] = from[0];
				to[1] = from[1];
			}
		}
	}
}

void
view_hud_put(const uint8_t *dots, const uint32_t cells[VIEW_HUD_HEIGHT / 8][3])
{
	for (uint32_t row = 0; row < (VIEW_HUD_HEIGHT / 8); row++) {
		for (uint32_t column = 0; column < (VIEW_WIDTH / 8); column++) {
			uint32_t pitch, place;

			if ((((cells[row][column >> 5] >> (column & 31)) & 1) == 0) || ((place = _part_cell(column, row, &pitch)) == 0)) {
				continue;
			}

			const uint32_t *from = (const uint32_t *)(dots + (row * 8 * VIEW_WIDTH) + (column * 8));
			volatile uint32_t *to = (volatile uint32_t *)place;

			for (uint32_t y = 0; y < 8; y++, from += VIEW_WIDTH / 4, to += pitch / 4) {
				to[0] = from[0];
				to[1] = from[1];
			}
		}
	}
}

void
view_tabs_put(const uint8_t *dots, const uint32_t cells[VIEW_TABS_HEIGHT / 8][3])
{
	_halves_put(_tabs_dots, dots, VIEW_TABS_HEIGHT / 8, cells);
}

void
view_over_set(bool tabs, view_hud_t hud)
{
	_window_new = _window_new || (tabs != _tabs_on) || (hud != _hud_on);
	_tabs_on = tabs;
	_hud_on = hud;
}

/* In double-density interlace the VDP1 changes its frame buffers every field and draws a field's lines at a time: a list sent now
 * is drawn after the next V blank and seen after the one that follows, and that one is the scroll's. */
static void
_show(uint32_t count)
{
	cpu_perf_t time;

	_time_begin(&time);
	while ((view_fields - _shown) < (FIELDS_FRAME - 1)) {
	}
	vdp2_sync_wait();
	(void)vdp1_sync_draw_wait((uint16_t)count);
	if (_window_new) {
		_window_make();
		count = _list_end(count);
	}
	vdp1_sync_cmdt_put(_list, (uint16_t)count, 0);
	vdp1_sync_render();
	vdp1_sync();
	vdp1_sync_wait();
	_time_end(&time, VIEW_WAIT);

	const uint32_t fields = view_fields - _shown;

	if (_map_hidden && !_cut_on) {
		_map_hidden = false;
		vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0);
	}
	_shown = view_fields;
	VIEW_COUNT(view_figures.fields[(fields < 8) ? fields : 7]++);
	VIEW_COUNT(view_figures.frames++);
	vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, FIX16(0) + ((_camera_x & 1023) << 16));
	vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, FIX16(0) + ((_camera_y & 511) << 16));
	vdp2_sync();
}

static cpu_job_id_t _job;

void
view_frame_start(void)
{
	static const cpu_job_t job = { .run = _draws_slave, .where = CPU_JOB_SLAVE };
	cpu_perf_t time;

	_retired_free();
	_time_begin(&time);
	if (_map_moved) {
		_pieces_check();
	}
	_things_place();
	*_end_of(0) = -1;
	*_end_of(1) = (int32_t)_draw_count;
	_job = (_draw_count != 0) ? cpu_jobs_post(&job) : CPU_JOB_NONE;
	_time_end(&time, VIEW_LIST);

	_time_begin(&time);

	const uint32_t drawn = _ring_move();

	VIEW_COUNT(view_figures.parts += drawn);
	if (drawn != 0) {
		_time_end(&time, VIEW_RING);
	}
	if (_map_moved) {
		_time_begin(&time);
		_light_move();
		_time_end(&time, VIEW_LIGHT);
	}
	_map_moved = false;
}

void
view_frame_end(void)
{
	cpu_perf_t time;

	_time_begin(&time);
	_draws_master();
	if (_job != CPU_JOB_NONE) {
		cpu_jobs_job_wait(_job);
	}
	_draws_rest();
	_time_end(&time, VIEW_PICTURES);

	const uint32_t count = _list_make();

	_thing_count = 0;
	_show(count);
}

view_thing_t *
view_thing_add(void)
{
	if (_thing_count == VIEW_THINGS) {
		VIEW_COUNT(view_figures.no_room++);
		return NULL;
	}
	return &_things[_thing_count++];
}

void
view_map_changed(void)
{
	_map_moved = true;
}

void
view_camera_set(int32_t x, int32_t y)
{
	_camera_x = x - (VIEW_WIDTH / 2);
	_camera_y = y - VIEW_MIDDLE;
}

int32_t
view_left(int32_t x, int32_t y)
{
	return ((x - y) * 32) + ORIGIN_X;
}

int32_t
view_top(int32_t x, int32_t y)
{
	return ((x + y) * 16) + ORIGIN_Y;
}

const uint8_t *
view_lights(void)
{
	return _lights[0];
}

void
view_text(uint32_t column, uint32_t row, const char *text)
{
	const uint8_t * const font = dbgio_font_default_get()->cg;

	for (; *text != 0; text++, column++) {
		uint32_t pitch;
		volatile uint8_t *to = (volatile uint8_t *)_part_cell(column, row, &pitch);

		if (to == NULL) {
			continue;
		}
		for (uint32_t y = 0; y < 8; y++, to += pitch) {
			for (uint32_t x = 0; x < 8; x++) {
				to[x] = (((font[((uint32_t)*text * 8) + y] >> x) & 1) != 0) ? 0xFF : 0x3F;
			}
		}
	}
	view_over_set(_tabs_on, VIEW_HUD_PLANE);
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

/* A level's colours and its lights. */
static void
_screen_load(const uint8_t *file)
{
	const screen_t * const screen = (const screen_t *)file;
	const uint16_t * const palettes = (const uint16_t *)(file + screen->palettes);

	volatile uint16_t * const colours = (volatile uint16_t *)(_cut_on ? COLOURS_VRAM : VDP2_CRAM_ADDR(0));

	for (uint32_t i = 0; i < (VIEW_LEVELS * VIEW_COLOURS); i++) {
		colours[i] = palettes[i];
	}
	memcpy(_lights, file + screen->lights, sizeof(_lights));
}

static void
_screens_init(void)
{
	plane_banks_screens_t screens;
	plane_banks_plan_t plan;

	memset(&screens, 0, sizeof(screens));
	screens.hires = true;
	screens.vcs_bank = PLANE_BANKS_NONE;
	screens.nbg[0] = (plane_banks_screen_t){ .on = true, .colours = PLANE_BANKS_COLOURS_256, .reduction = 1, .pn_size = 0x8000,
	    .cg_size = RING_CELLS_X * RING_CELLS_Y * CELL_SIZE, .pn_bank = 3, .cg_bank = 0 };

	const plane_banks_fail_t fail = plane_banks_set(&screens, &plan);

	if (fail.lack != PLANE_BANKS_FED) {
		printf("the banks' plan: %d, screen %d\n", fail.lack, fail.which);
		abort();
	}
	vdp2_cram_mode_set(VDP2_CRAM_MODE_1);
	_plane_set(VDP2_SCRN_NBG0, NAMES_VRAM, RING_VRAM, PRIORITY_MAP);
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
	vdp1_vram_partitions_set(COMMANDS + WINDOW_COMMANDS + HUD_COMMANDS, (UNITS * UNIT_SIZE) + (VIEW_WIDTH * OVER_ROWS) + (2 * ORB_SIZE), 0, 0);
	vdp1_vram_partitions_get(&vram);
	_characters = (uint32_t)vram.texture_base;
	_window_dots = _characters + (UNITS * UNIT_SIZE);
	_tabs_dots = _window_dots + (VIEW_WIDTH * VIEW_WINDOW_HEIGHT);
	_hud_dots = _tabs_dots + (VIEW_WIDTH * VIEW_TABS_HEIGHT);
	_orb_dots = _hud_dots + (VIEW_WIDTH * VIEW_HUD_HEIGHT);
	_window_list = (uint32_t)vram.cmdt_base + (COMMANDS * sizeof(vdp1_cmdt_t));
	_hud_list = _window_list + (WINDOW_COMMANDS * sizeof(vdp1_cmdt_t));
	memset((void *)_window_dots, 0, (VIEW_WIDTH * OVER_ROWS) + (2 * ORB_SIZE));
	_over_make();
	memset(_list, 0, sizeof(_list));
	_list[0].cmd_ctrl = CTRL_SYSTEM_CLIP;
	_list[0].cmd_xc = VIEW_WIDTH - 1;
	_list[0].cmd_yc = VIEW_HEIGHT - 1;
	_list[1].cmd_ctrl = CTRL_LOCAL;
}

/* What becomes of a block. */
#define BLOCK_MAP		1	/* a piece that the map has now has it */
#define BLOCK_LATER		2	/* only a piece that may come later */
#define BLOCK_MOVED		4	/* it goes to low work RAM */

static void
_pieces_mark(uint8_t *used, uint32_t piece, uint8_t mark)
{
	const uint32_t blocks = (uint32_t)_high * 2;

	for (uint32_t n = 0; (piece < (_pieces + _specials)) && (n < blocks); n++) {
		used[_micros[(piece * blocks) + n] & BLOCK_NUMBER] |= mark;
	}
}

/* Words, down to a lower address: the cartridge has no use for more at once, and the two may lie over each other. */
static void
_words_move(uint8_t *to, const uint8_t *from, uint32_t size)
{
	uint32_t *to_word = (uint32_t *)to;
	const uint32_t *word = (const uint32_t *)from;

	for (; size != 0; size -= sizeof(*word)) {
		*to_word++ = *word++;
	}
}

uint32_t
view_tiles_open(uint8_t *file, const view_map_t *map)
{
	const tiles_t tiles = *(const tiles_t *)file;
	const uint32_t * const places = (const uint32_t *)(file + tiles.places);

	if (tiles.magic != TILES_MAGIC) {
		printf("not the tiles\nEND\n");
		abort();
	}
	_map = *map;
	_pieces = tiles.pieces;
	_specials = tiles.specials;
	_high = (int32_t)tiles.high;

	const uint32_t micros = (_pieces + _specials) * (uint32_t)_high * 2 * sizeof(uint16_t);

	_micros = malloc(micros);
	memcpy(_micros, file + tiles.micros, micros);
	/* One more: where the last one ends. The table in the file is written over below. */
	_blocks = malloc((tiles.blocks + 2) * sizeof(*_blocks));
	for (uint32_t i = 0; i <= (tiles.blocks + 1); i++) {
		_blocks[i] = file + tiles.data + places[i];
	}

	uint8_t * const used = calloc(tiles.blocks + 1, 1);
	uint32_t moved = 0;

	for (uint32_t i = 0; i < (VIEW_MAP * VIEW_MAP); i++) {
		_pieces_mark(used, _map.pieces[i], BLOCK_MAP);
	}
	for (uint32_t i = 0; i < _specials; i++) {
		_pieces_mark(used, _pieces + i, BLOCK_LATER);
	}
	for (uint32_t i = _map.later_first; i < _map.later_last; i++) {
		_pieces_mark(used, i, BLOCK_LATER);
	}
	for (uint32_t i = 1; i <= tiles.blocks; i++) {
		const uint32_t size = (uint32_t)(_blocks[i + 1] - _blocks[i]);

		if (((used[i] & BLOCK_MAP) != 0) && ((moved + size) <= _map.blocks_room)) {
			used[i] |= BLOCK_MOVED;
			moved += size;
		}
	}
	_moved = (moved != 0) ? malloc(moved) : NULL;

	uint8_t *to = _moved, *kept = file;

	for (uint32_t i = 1; i <= tiles.blocks; i++) {
		const uint8_t * const from = _blocks[i];
		const uint32_t size = (uint32_t)(_blocks[i + 1] - from);
		uint8_t ** const place = ((used[i] & BLOCK_MOVED) != 0) ? &to : &kept;

		/* A piece that nobody told of is a hole, and not what lies there now. */
		_blocks[i] = NULL;
		if (used[i] != 0) {
			_words_move(*place, from, size);
			_blocks[i] = *place;
			*place += size;
		}
	}
	free(used);
	/* A block that isn't there is number 0 in its pieces. */
	for (uint32_t i = 0; i < (micros / sizeof(uint16_t)); i++) {
		if (((_micros[i] & BLOCK_NUMBER) != 0) && (_blocks[_micros[i] & BLOCK_NUMBER] == NULL)) {
			_micros[i] = 0;
		}
	}
	_seen = malloc(VIEW_MAP * VIEW_MAP * sizeof(uint16_t));
	for (uint32_t i = 0; i < (VIEW_MAP * VIEW_MAP); i++) {
		_seen[i] = (uint16_t)_seen_make(i);
	}
	return (uint32_t)(kept - file);
}

static void
_init(void)
{
	if (!_started) {
		_started = true;
		cpu_jobs_init();
		_large = malloc(PICTURE_LARGE);
		memset(_held_of, HELD_NONE, sizeof(_held_of));
		/* The cells of a tile's box, 8x4: the diamond, and what is out of it at each corner. */
		for (int32_t y = 0; y < 4; y++) {
			for (int32_t x = 0; x < 8; x++) {
				const int32_t across = (x * 8) + 4 - 32, down = ((y * 8) + 4 - 16) * 2;

				_corner[((y / 2) * 2) + (x / 4)][((y & 1) * 4) + (x & 3)] = ((abs(across) + abs(down)) > 32) ? 1 : 0;
			}
		}
		_screens_init();
		vdp_sync_vblank_in_after_set(_field_count, NULL);
	}
}

void
view_start(const uint8_t *screen)
{
	if (((const screen_t *)screen)->magic != SCREEN_MAGIC) {
		printf("not the screen\nEND\n");
		abort();
	}
	_map_moved = true;
	_specials_late = _map.town ? 2 : 0;
	memcpy(_open, _map.rooms_open, sizeof(_open));
	_init();
	_screen_load(screen);
	memset(_parts, 0xFF, sizeof(_parts));
	/* The ring still has the last level: it is seen with the first frame. */
	_map_hidden = true;
	if (!_cut_on) {
		vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	}
}

void
view_cut(const uint8_t *file)
{
	const cut_t * const cut = (const cut_t *)file;

	if (cut->magic != CUT_MAGIC) {
		printf("not a loading's picture\nEND\n");
		abort();
	}
	_init();
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	vdp2_sync();
	vdp2_sync_wait();
	_cut_on = true;
	_cut_dots = _window_dots + (VIEW_WIDTH * VIEW_WINDOW_HEIGHT) - CUT_SIZE;
	_cut_bar = 0;
	_cut_line = cut->bar;
	_cut_colour = (uint8_t)cut->bar_colour;
	for (uint32_t i = 0; i < (CUT_SIZE / 4); i++) {
		((volatile uint32_t *)_cut_dots)[i] = cut->dots[i];
	}
	for (uint32_t i = 0; i < VIEW_COLOURS; i++) {
		((volatile uint16_t *)VDP2_CRAM_ADDR(0))[i] = cut->colours[i];
	}
	for (uint32_t i = 0; i < 4; i++) {
		vdp1_cmdt_t * const command = &_list[2 + i];

		command->cmd_ctrl = 0;
		command->cmd_pmod = MODE_SPRITE;
		command->cmd_srca = (uint16_t)(((_cut_dots & 0x7FFFF) + (i * CUT_WIDTH * CUT_HEIGHT)) / 8);
		command->cmd_size = (uint16_t)(((CUT_WIDTH / 8) << 8) | CUT_HEIGHT);
		command->cmd_xa = (int16_t)((i & 1) * CUT_WIDTH);
		command->cmd_ya = (int16_t)((i >> 1) * CUT_HEIGHT);
	}
	_show(_list_end(7));
}

void
view_cut_bar(uint32_t part, uint32_t whole)
{
	const uint32_t to = (part >= whole) ? CUT_BAR_WIDTH : ((part * CUT_BAR_WIDTH) / whole);

	if (!_cut_on) {
		return;
	}
	for (; _cut_bar < to; _cut_bar++) {
		const uint32_t x = CUT_BAR_X + _cut_bar;

		for (uint32_t y = _cut_line; y < (_cut_line + CUT_BAR_HEIGHT); y++) {
			const uint32_t piece = ((y / CUT_HEIGHT) * 2) + (x / CUT_WIDTH);

			((volatile uint8_t *)_cut_dots)[(((piece * CUT_HEIGHT) + (y % CUT_HEIGHT)) * CUT_WIDTH) + (x % CUT_WIDTH)] = _cut_colour;
		}
	}
}

void
view_cut_end(void)
{
	if (!_cut_on) {
		return;
	}
	_thing_count = 0;
	/* One list for each frame buffer: none has the picture when the colours are the level's. */
	for (uint32_t i = 0; i < 2; i++) {
		_show(_list_make());
	}
	for (uint32_t i = 0; i < ((VIEW_WIDTH * VIEW_WINDOW_HEIGHT) / 4); i++) {
		((volatile uint32_t *)_window_dots)[i] = 0;
	}
	for (uint32_t i = 0; i < (VIEW_LEVELS * VIEW_COLOURS); i++) {
		((volatile uint16_t *)VDP2_CRAM_ADDR(0))[i] = ((volatile uint16_t *)COLOURS_VRAM)[i];
	}
	_cut_on = false;
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
}

void
view_stop(void)
{
	if (!_started || (_seen == NULL)) {
		return;
	}
	view_window_set(0, 0, 0, 0);
	view_over_set(false, VIEW_HUD_NONE);
	/* An empty list, and the ones before it are done with: the pictures' memory is free. */
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	_thing_count = 0;
	for (uint32_t i = 0; i < 2; i++) {
		_things_place();
		_show(_list_make());
		_retired_free();
	}
	free(_micros);
	free(_blocks);
	free(_moved);
	free(_seen);
	_seen = NULL;
}

void
user_init(void)
{
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_DOUBLE, VDP2_TVMD_HORZ_HIRESO_A, VDP2_TVMD_VERT_224);
	vdp2_scrn_back_color_set(BACK_VRAM, RGB1555(1, 0, 0, 0));
	vdp2_tvmd_display_set();
}

void
view_pictures_drop(uint32_t number)
{
	if (_held_of[number] != HELD_NONE) {
		_held[_held_of[number]].table = NULL;
	}
}
