/**
 *    Name:         view.c
 *    Description:  view.h's work. The floor and the walls are NBG0, 8x8 cells of 256 colours: a ring of 704x480 dots where only the
 *                  parts that come in at an edge are drawn. A cell's palette, one of 8, is its light, so a light changes by writing
 *                  names and no dot: Janus's page_plane.h places it and leaves the writing to here. The VDP1 draws what stands on the
 *                  tiles, and the windows and the HUD over it, by draw_list.h: the two SH-2 take each picture out of the cartridge, cut
 *                  it by the walls in front and leave it in the VDP1's memory, which is texture_cache.h's: it stays there while there
 *                  is room, for whoever has the same one. In the 640-dot modes the frame buffer has 8 bits a dot (ST-013-R3 Table 4.2),
 *                  so a sprite has the first palette's colours and its light goes in its dots.
 *    Version:      0.4.0
 *    Created:      26-12-2026
 *    Modified:     29-12-2026 (0.2.0: the plane, the list and the pictures by Janus's liblayer2d);
 *                  30-12-2026 (0.3.0: a frame begins without waiting for the last one's V blank, and the light and the parts ahead go in the
 *                  time to spare);
 *                  01-01-2027 (0.4.0: the level's map over the game, chart.h)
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
#include <draw_list.h>
#include <mm/lwram.h>
#include <page_plane.h>
#include <texture_cache.h>
#include <window.h>

#include "chart.h"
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
#define AHEAD_SHARE		4	/* of the parts ahead still to be drawn, one in this many doesn't wait for the idle time */
#define AHEAD_MAX		(RING_COLUMNS + RING_ROWS)
#define BLOCK_NUMBER		0xFFF

/* The ring, in parts of 32 dots across and 16 down, and in cells. */
#define RING_COLUMNS		22
#define RING_ROWS		30
#define RING_WIDTH		(RING_COLUMNS * BLOCK_WIDTH)
#define RING_HEIGHT		(RING_ROWS * STRIP_HEIGHT)
#define RING_CELLS_X		(RING_WIDTH / 8)
#define RING_CELLS_Y		(RING_HEIGHT / 8)
#define PART_NONE		0xFFFFFFFFUL

/* VDP2 VRAM: the ring in A0, A1 and the first 74 KB of B0, and its names in B1. The chart (chart.h) has the rest of B0 and 32 KB of B1. Of
 * the four timings that a bank has in these modes the two planes take three, in B0 and B1 together: the one left is the CPU's, which writes
 * the light's names and the cells while the picture is shown (ST-058-R2 section 3.2, plane_banks.h's cpu_banks). */
#define CELL_SIZE		64
#define CELLS_BANK		0
#define NAMES_BANK		3
#define BANKS_ALL		0xF
#define NAMES_BANK_KEPT		0x10000	/* its second half has COLOURS_VRAM and BACK_VRAM */
#define PLANE_PAGES		2	/* side by side: the ring is wider than one */
#define BACK_VRAM		VDP2_VRAM_ADDR(3, 0x1FFFE)
#define PAGE_CELLS		PAGE_PLANE_PAGE_NAMES
#define PAGE_NAMES		(PAGE_CELLS * PAGE_CELLS)
/* A name of two words (ST-058-R2 section 4.6): the palette in bits 22 to 16, of which 256 colours take the high three. */
#define NAME_LEVEL		20
/* The darkest level's colours are all black, and its cells are shown by one that is clear, over the back screen's black: so no cell has its
 * palette, and the chart's 16 colours are there. */
#define CHART_COLOURS		((VIEW_DARK * VIEW_COLOURS) / 16)
#define RING_BYTES		(RING_CELLS_X * RING_CELLS_Y * CELL_SIZE)

/* The VDP1's memory for the pictures: 76 KB at the most are on the screen in a fight of level 2, and the rest keeps the last ones. */
#define PICTURES_SIZE		(178 * 1024)
#define TEXTURES		128
#define TEXTURES_KEPT		TEXTURE_CACHE_KEPT_FRAMES_DEFAULT
/* A picture's key: its frame, its colours and where the walls cut it. No address of the work RAMs or the cartridge has the high four bits
 * (SH7604's cached area), and they have what else makes it another one. */
#define KEY_HIGH		28
#define KEY_HIGH_MASK		0xFU
#define KEY_TOP			14	/* a place in the plane is under 1 << 14, across and down */
#define PICTURE_ROOM		7424	/* every character's; a few objects are larger */
#define PICTURE_LARGE		12288	/* 104 x 111, the largest object's */
#define HELD_MAX		VIEW_THINGS
#define HELD_NONE		0xFF
/* The frame's list: the things, or the loading's picture, the chart's arrow, and the two runs of tables that stay in the VDP1's memory. */
#define LIST_TABLES		(DRAW_LIST_PREAMBLE_COUNT + VIEW_THINGS + 3 + DRAW_LIST_END_COUNT)
#define DEPTH_THINGS		2	/* the farthest; those of one depth are drawn in the order they are added */
#define DEPTH_WINDOW		1
#define DEPTH_OVER		0
/* The window over the view, a plane of 640 dots a line: a sprite's lines follow each other in the memory, so each line of it is one, or
 * two where it is wider than a sprite may be (504 dots, ST-013-R3 section 6.4). They are written when the window's place changes. */
#define WINDOW_TABLES		(VIEW_WINDOW_HEIGHT * 2)
#define WINDOW_HALF		320
#define WINDOW_WIDEST		504
#define WINDOW_TOP		40	/* its first row on the screen, under the sections' line */
/* What goes over the view and the window, two planes of 640 dots a line: the sections' line at the top and the HUD at the bottom. Each is
 * two sprites, its halves, one after the other in the memory. */
#define TABS_TOP		16
#define HUD_TOP			380
#define OVER_TABLES		8	/* the line's two halves and the plane's six parts; with the orbs they are fewer */
#define OVER_ROWS		(VIEW_WINDOW_HEIGHT + VIEW_TABS_HEIGHT + VIEW_HUD_HEIGHT)
#define ORB_SIZE		(VIEW_ORB_WIDTH * VIEW_ORB_HEIGHT)
#define ORB_LEFT		15	/* and the other one's right is as far from its side */
#define ORB_TOP			(SCREEN_HEIGHT - VIEW_ORB_HEIGHT)
#define ORB_GAP			8	/* between the spell and the belt */
#define HALF_WIDTH		320

/* The chart is over what stands on the floor, as the original's, but the windows and the HUD are sprites too: with a window open it goes
 * under all of them, and without one it isn't shown where the HUD is. */
#define PRIORITY_MAP		1
#define PRIORITY_CHART_UNDER	2
#define PRIORITY_SPRITES	3
#define PRIORITY_CHART_OVER	4
#define CHART_TOP		(ORB_TOP - 1)	/* the last row above the orbs */
#define CHART_BETWEEN_LEFT	(ORB_LEFT + VIEW_ORB_WIDTH)	/* and between them, down to the words over the belt */
#define CHART_BETWEEN_TOP	347
#define CHART_ARROW_SIZE	(CHART_ARROW_WIDTH * CHART_ARROW_HEIGHT)
/* A block of it takes up to this many lines of the 262 a field has, and no frame is to begin later for it. */
#define CHART_LINES		48
#define LINES_FIELD		262
#define LINES_SHOWN		224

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

/* The picture that a thing had in the last frame, and what it was made from. */
typedef struct held {
	const art_frame_t *frame;	/* NULL: nothing */
	const uint8_t *table;
	int16_t left, top;		/* its tile's box */
	int16_t draw_x, draw_y;		/* the picture's corner from there */
	texture_cache_entry_t *texture;	/* the last frame used it, so it is still there in this one */
	uint16_t number, change;
	uint8_t w, h;
	bool cut, seen;
} held_t;

typedef struct draw {
	const view_thing_t *thing;
	const held_t *held;
	uint32_t to;			/* in the VDP1's memory */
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
static bool _light_moved;	/* the ring's light isn't all the map's yet */
static int32_t _light_row;	/* and the row of boxes that is next */
static uint32_t _ahead[AHEAD_MAX], _ahead_count;	/* the ring's parts that nobody sees yet, still to be drawn */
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
static texture_cache_t _textures;
static texture_cache_entry_t _texture_records[TEXTURES];
static uint32_t _remade_number = VIEW_NUMBERS, _remade;	/* the thing whose art is other bytes at the same place, and how many times */
static draw_t _draws[VIEW_THINGS];
static uint32_t _draw_count;
static volatile int32_t _ends[2] __aligned(16);	/* the draw each CPU is at, the slave from the first and the master from the last */
static uint32_t _window_dots, _tabs_dots, _hud_dots, _orb_dots, _arrow_dots;
static draw_list_kept_t _window_run, _over_run;
static bool _cut_on, _map_hidden;
static uint32_t _cut_dots, _cut_bar, _cut_line;
static uint8_t _cut_colour;
static bool _window_new, _tabs_on;
static view_hud_t _hud_on;
static int32_t _window_x, _window_y, _window_w, _window_h;

static uint8_t _list_memory[DRAW_LIST_MEMORY_SIZE(LIST_TABLES)] __aligned(DRAW_LIST_MEMORY_ALIGN);
static page_plane_t _plane;
static volatile uint32_t *_cells, *_names;	/* the plane's, in the VDP2's memory */
static uint32_t _cell_first, _cell_clear;	/* the first cell's number in a name, and a clear one's */
static uint32_t _shown;		/* the field the last list sent is taken at */
enum { SENT_NONE, SENT_WAITS, SENT_BLANKED };
static volatile uint32_t _sent;	/* the last list sent waits for its V blank, or is in it */
static int32_t _sent_x, _sent_y;	/* and its camera */
static bool _chart_on, _sent_chart, _sent_over;		/* the chart is shown; and how it is in the last list sent */
static int32_t _chart_x, _chart_y, _sent_chart_x, _sent_chart_y;
static int32_t _arrow_x, _arrow_y;
static bool _chart_shown;	/* as the registers have it */
static uint32_t _arrow;
static void _list_blanked(void);

static void
_field_count(void *work __unused)
{
	view_fields++;
	_list_blanked();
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
	uint32_t number = _cell_first + (((place_y * 2 * RING_CELLS_X) + (place_x * 4)) * 2);
	const uint32_t own = (key & 0xF) << NAME_LEVEL, other = (key >> 4) << NAME_LEVEL;
	/* A dark cell's name is the clear one's: of the other bits it has none. */
	const uint32_t own_bits = ((key & 0xF) != VIEW_DARK) ? ~0UL : 0, other_bits = ((key >> 4) != VIEW_DARK) ? ~0UL : 0;
	const uint32_t own_name = (own_bits != 0) ? own : _cell_clear, other_name = (other_bits != 0) ? other : _cell_clear;
	const uint8_t *corner = _corner[((row & 1) * 2) + (column & 1)];
	volatile uint32_t *name = _names + (((x / PAGE_CELLS) % PLANE_PAGES) * PAGE_NAMES) + ((y % PAGE_CELLS) * PAGE_CELLS) + (x % PAGE_CELLS);

	for (uint32_t line = 2; line != 0; line--) {
		name[0] = (corner[0] != 0) ? (((number + 0) & other_bits) | other_name) : (((number + 0) & own_bits) | own_name);
		name[1] = (corner[1] != 0) ? (((number + 2) & other_bits) | other_name) : (((number + 2) & own_bits) | own_name);
		name[2] = (corner[2] != 0) ? (((number + 4) & other_bits) | other_name) : (((number + 4) & own_bits) | own_name);
		name[3] = (corner[3] != 0) ? (((number + 6) & other_bits) | other_name) : (((number + 6) & own_bits) | own_name);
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
	volatile uint32_t *to = _cells + ((((y % RING_CELLS_Y) * RING_CELLS_X) + (x % RING_CELLS_X)) * (CELL_SIZE / sizeof(uint32_t)));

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

/* The ring has a column and a row of parts more than the view: they are the ones ahead, by the way the view goes, and are drawn before
 * anybody sees them, in the time a frame has to spare (_idle_work): here they took 6 to 8 ms of every frame of a walk, and the frames with
 * a tick of the game didn't fit in their two fields. With no time to spare a share of them is drawn here all the same, so that they are never
 * all left for the frame that shows them. A part of the view that isn't there is drawn at once. Gives how many were drawn. */
static uint32_t
_ring_move(void)
{
	static int32_t last_x, last_y;
	static bool right = true, below = true;
	const int32_t column = _camera_x / BLOCK_WIDTH, row = _camera_y / STRIP_HEIGHT;
	const int32_t end_column = (_camera_x + VIEW_WIDTH - 1) / BLOCK_WIDTH, end_row = (_camera_y + VIEW_HEIGHT - 1) / STRIP_HEIGHT;
	uint32_t drawn = 0, ahead = 0, share = _ahead_count / AHEAD_SHARE;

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

				if (!seen && (share == 0)) {
					if (ahead < AHEAD_MAX) {
						_ahead[ahead++] = want;
					}
				} else {
					share -= seen ? 0 : 1;
					VIEW_COUNT(view_figures.parts_late += seen ? 1 : 0);
					parts[place] = want;
					_part_draw(x, y);
					drawn++;
				}
			}
			place = (place == (RING_COLUMNS - 1)) ? 0 : (place + 1);
		}
	}
	_ahead_count = ahead;
	return drawn;
}

/* The names of the parts whose light is another, a tile's box at a time: its four quarters have its own level and one corner's each. It goes
 * on from the row of boxes it was left at, `rows` of them at the most: the ring may have moved meanwhile, and what came in has its light. */
static void
_light_move(int32_t rows)
{
	uint32_t written = 0;
	int32_t by = (_light_row > (_row >> 1)) ? _light_row : (_row >> 1);
	const int32_t last = (_row + RING_ROWS - 1) >> 1;

	const uint32_t first = (uint32_t)(_column & ~1) % RING_COLUMNS;
	uint32_t box_y = (uint32_t)(by * 2) % RING_ROWS;

	/* The ring has whole boxes, so a box's quarters are never at its two ends; and no division in the loop, which is a call. */
	for (; (by <= last) && (rows != 0); by++, rows--, box_y = (box_y == (RING_ROWS - 2)) ? 0 : (box_y + 2)) {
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
	_light_row = by;
	_light_moved = by <= last;
	VIEW_COUNT(view_figures.names += written);
}

/* The lines there are to the end of the field, which is where the V blank begins. */
static uint32_t
_lines_left(void)
{
	vdp2_tvmd_extern_latch();

	const uint32_t line = vdp2_tvmd_vcount_get() >> 1;	/* the field is in its last bit: these modes are interlaced */

	return (line < LINES_SHOWN) ? (LINES_SHOWN - line) : (LINES_FIELD - line + LINES_SHOWN);
}

/* A little of what the next frame would do first, false when there is nothing: the light the game has changed, which it has by now,
 * the parts of the ring that are ahead, and the chart, whether it is shown or not. */
static bool
_idle_work(void)
{
	if (_light_moved) {
		_light_move(1);
		return true;
	}
	while (_ahead_count != 0) {
		const uint32_t want = _ahead[--_ahead_count];
		const int32_t column = (int32_t)(want >> 16), row = (int32_t)(want & 0xFFFF);
		uint32_t * const part = &_parts[(uint32_t)row % RING_ROWS][(uint32_t)column % RING_COLUMNS];

		if (*part != want) {
			*part = want;
			_part_draw(column, row);
			return true;
		}
	}
	/* The pictures of this frame are made: the master's place for one is free. */
	return (_lines_left() >= CHART_LINES) && chart_work(_pictures[0]);
}

/* A tile's piece and what is over it, in one number: there are fewer than 2048 pieces and 32 specials. */
static inline uint32_t
_seen_make(uint32_t place)
{
	return _map.pieces[place] | ((uint32_t)_map.specials[place] << 11);
}

/* Takes out the pictures that no list has any more: the ones cut by walls that are others now, or all of them. So the count that tells the
 * old from the new in a key may begin again. */
static void
_textures_sweep(bool all)
{
	const uint32_t frame = texture_cache_frame_get(&_textures);
	texture_cache_entry_t *next;

	for (texture_cache_entry_t *texture = texture_cache_above(&_textures, NULL); texture != NULL; texture = next) {
		next = texture_cache_above(&_textures, texture);
		if (((frame - texture->used_at) >= TEXTURES_KEPT) && (all || ((texture->key[2] & ((1UL << KEY_HIGH) - 1)) != 0))) {
			texture_cache_remove(&_textures, texture);
		}
	}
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
	if (changed) {
		_change++;
		_textures_sweep(false);
	}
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

/* The thing's picture as it is now: the one that the memory has, or room for it, and then it is to be made. NULL: no room. */
static texture_cache_entry_t *
_texture_get(const view_thing_t *thing, int32_t left, int32_t top, bool cut, bool *made)
{
	const uint32_t remade = (thing->number == _remade_number) ? (_remade & KEY_HIGH_MASK) : 0;
	const uint32_t frame = (uint32_t)(uintptr_t)thing->frame | (cut ? (((uint32_t)(thing->x + thing->y) & KEY_HIGH_MASK) << KEY_HIGH) : 0);
	const uint32_t table = (uint32_t)(uintptr_t)thing->table | (cut ? (((uint32_t)_change & KEY_HIGH_MASK) << KEY_HIGH) : 0);
	const uint32_t place = (cut ? ((uint32_t)left | ((uint32_t)top << KEY_TOP)) : 0) | (remade << KEY_HIGH);
	texture_cache_entry_t *texture = texture_cache_find(&_textures, frame, table, place);

	*made = texture != NULL;
	return *made ? texture : texture_cache_add(&_textures, frame, table, place, (uint32_t)thing->frame->w * thing->frame->h);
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
	uint32_t shown = 0, used __unused = 0;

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
			bool made;
			texture_cache_entry_t * const texture = _texture_get(thing, thing->left, thing->top, cut, &made);

			if (texture == NULL) {
				/* The old picture, if there is one, for a frame more. */
				VIEW_COUNT(view_figures.no_room++);
				if (held->frame == NULL) {
					continue;
				}
				texture_cache_use(&_textures, held->texture);
			} else {
				held->frame = frame;
				held->table = thing->table;
				held->texture = texture;
				held->w = frame->w;
				held->h = frame->h;
				held->draw_x = (int16_t)draw_x;
				held->draw_y = (int16_t)draw_y;
				held->cut = cut;
				if (!made) {
					_draws[_draw_count++] = (draw_t){ .thing = thing, .held = held, .to = (uint32_t)(uintptr_t)texture->vram, .done = false };
					VIEW_COUNT(view_figures.dots += (uint32_t)frame->w * frame->h);
				}
			}
		} else {
			texture_cache_use(&_textures, held->texture);
		}
		VIEW_COUNT(used += held->texture->size);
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
		_held[i].frame = _held[i].seen ? _held[i].frame : NULL;
		_held[i].seen = false;
	}
	VIEW_COUNT(view_figures.units_worst = ((used / 1024) > view_figures.units_worst) ? (used / 1024) : view_figures.units_worst);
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

	volatile uint32_t *to = (volatile uint32_t *)draw->to;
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

/* A sprite of 256 colours, with 255 a colour and not an end code (ST-013-R3 section 6.4). */
static draw_list_sprite_t
_sprite_make(uint32_t dots, int32_t w, int32_t h, int32_t x, int32_t y)
{
	return (draw_list_sprite_t){ .form = DRAW_LIST_FORM_NORMAL, .points = { { .x = (int16_t)x, .y = (int16_t)y } }, .char_base = dots,
	    .width = (uint16_t)w, .height = (uint16_t)h, .draw_mode = { .color_mode = VDP1_CMDT_CM_CB_256, .end_code_disable = 1 } };
}

static void
_run_put(draw_list_kept_t *run, uint32_t dots, int32_t w, int32_t h, int32_t x, int32_t y)
{
	const draw_list_sprite_t sprite = _sprite_make(dots, w, h, x, y);

	(void)draw_list_kept_sprite_add(run, &sprite);
}

/* The things from the back to the front, the window, and what is over both. */
static void
_list_make(void)
{
	draw_list_begin(NULL);
	for (uint32_t i = 0; i < _thing_count; i++) {
		const view_thing_t * const thing = &_things[_sorted[i]];
		const held_t * const held = &_held[_held_of[thing->number]];
		const draw_list_sprite_t sprite = _sprite_make((uint32_t)(uintptr_t)held->texture->vram, held->w, held->h,
		    thing->left + held->draw_x - _camera_x, thing->top + held->draw_y - _camera_y);

		(void)draw_list_sprite_add(&sprite, DEPTH_THINGS);
	}
	if (_chart_on) {
		const draw_list_sprite_t sprite = _sprite_make(_arrow_dots + (_arrow * CHART_ARROW_SIZE), CHART_ARROW_WIDTH, CHART_ARROW_HEIGHT, _arrow_x, _arrow_y);

		(void)draw_list_sprite_add(&sprite, DEPTH_THINGS);
	}
	if (_window_w > 0) {
		(void)draw_list_kept_add(&_window_run, DEPTH_WINDOW);
	}
	(void)draw_list_kept_add(&_over_run, DEPTH_OVER);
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

static void
_part_put(uint32_t part, int32_t x, int32_t y)
{
	_run_put(&_over_run, _part_dots(part), _hud_parts[part].w * 8, _hud_parts[part].h * 8, x, y);
}

/* The orbs at the sides, the spell and the belt in the middle between them, and the words over the belt. */
static void
_orbs_make(void)
{
	static const ui_box spell = UI_SPELL_BOX, belt = UI_BELT_BOX, info = UI_INFO_BOX;
	const int32_t left = (VIEW_WIDTH - (spell.w + ORB_GAP + belt.w)) / 2, belt_left = left + spell.w + ORB_GAP;

	_part_put(PART_SPELL, left, HUD_TOP);
	_part_put(PART_BELT, belt_left - (belt.x - (_hud_parts[PART_BELT].x * 8)), HUD_TOP + (_hud_parts[PART_BELT].y * 8));
	if (_hud_on == VIEW_HUD_ORBS) {
		_part_put(PART_INFO, belt_left + ((belt.w - info.w) / 2), HUD_TOP + belt.y - info.h - 2);
	}
	_run_put(&_over_run, _orb_dots, VIEW_ORB_WIDTH, VIEW_ORB_HEIGHT, ORB_LEFT, ORB_TOP);
	_run_put(&_over_run, _orb_dots + ORB_SIZE, VIEW_ORB_WIDTH, VIEW_ORB_HEIGHT, VIEW_WIDTH - ORB_LEFT - VIEW_ORB_WIDTH, ORB_TOP);
}

/* What is over the view and the window. */
static void
_over_make(void)
{
	draw_list_kept_begin(&_over_run);
	for (int32_t half = 0; _tabs_on && (half < 2); half++) {
		_run_put(&_over_run, _tabs_dots + (uint32_t)(half * HALF_WIDTH * VIEW_TABS_HEIGHT), HALF_WIDTH, VIEW_TABS_HEIGHT, half * HALF_WIDTH,
		    TABS_TOP);
	}
	if (_hud_on == VIEW_HUD_PLANE) {
		for (uint32_t i = 0; i < PARTS; i++) {
			_part_put(i, _hud_parts[i].x * 8, HUD_TOP + (_hud_parts[i].y * 8));
		}
	} else if (_hud_on >= VIEW_HUD_ORBS) {
		_orbs_make();
	}
	draw_list_kept_end(&_over_run);
}

/* The window's tables, once for each place it has, and what is over it. The VDP1 isn't drawing: each run has one place. */
static void
_window_make(void)
{
	_window_new = false;
	_over_make();
	draw_list_kept_begin(&_window_run);
	for (int32_t y = _window_y; (_window_w > 0) && (y < (_window_y + _window_h)); y++) {
		const uint32_t line = _window_dots + (uint32_t)(y * VIEW_WIDTH);

		if (_window_w <= WINDOW_WIDEST) {
			_run_put(&_window_run, line + (uint32_t)_window_x, _window_w, 1, _window_x, WINDOW_TOP + y);
		} else {
			_run_put(&_window_run, line, WINDOW_HALF, 1, 0, WINDOW_TOP + y);
			_run_put(&_window_run, line + WINDOW_HALF, WINDOW_HALF, 1, WINDOW_HALF, WINDOW_TOP + y);
		}
	}
	draw_list_kept_end(&_window_run);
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

/* The list that was sent is taken at the V blank after it, and is seen after the next one: that one is the scroll's too. Janus ends the
 * list's sync at the V-blank-out (vdp1_sync_wait), so the scroll is set there and goes with the V-blank-in that follows. */
static void
_list_blanked(void)
{
	_sent = (_sent == SENT_WAITS) ? SENT_BLANKED : _sent;
}

/* The chart's place, and whether it is over the sprites. */
static void
_chart_set(void)
{
	static const window_use_t over = { .w0 = true, .w1 = true, .w0_area = WINDOW_AREA_OUTSIDE, .w1_area = WINDOW_AREA_OUTSIDE, .logic = WINDOW_LOGIC_AND };

	vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG1, FIX16(0) + ((_sent_chart_x & 1023) << 16));
	vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG1, FIX16(0) + ((_sent_chart_y & 511) << 16));
	vdp2_scrn_priority_set(VDP2_SCRN_NBG1, _sent_over ? PRIORITY_CHART_OVER : PRIORITY_CHART_UNDER);
	window_screen_set(WINDOW_SCREEN_NBG1, _sent_over ? &over : NULL);
}

static void
_list_taken(void *work __unused)
{
	if (_sent != SENT_BLANKED) {
		return;
	}
	_sent = SENT_NONE;
	if (_map_hidden && !_cut_on) {
		_map_hidden = false;
		_chart_shown = false;
		vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0);
	}
	if (!_map_hidden && (_sent_chart != _chart_shown)) {
		_chart_shown = _sent_chart;
		vdp2_scrn_display_set(_chart_shown ? (VDP2_SCRN_DISPTP_NBG0 | VDP2_SCRN_DISPTP_NBG1) : VDP2_SCRN_DISPTP_NBG0);
	}
	if (_chart_shown) {
		_chart_set();
	}
	vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, FIX16(0) + ((_sent_x & 1023) << 16));
	vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, FIX16(0) + ((_sent_y & 511) << 16));
	vdp2_sync();
}

/* Until the list sent before is taken: its tables, and the pictures it doesn't use, may be written then. */
static void
_taken_wait(void)
{
	vdp1_sync_wait();
	while (_sent != SENT_NONE) {
	}
}

/* In double-density interlace the VDP1 changes its frame buffers every field and draws a field's lines at a time: a list sent now
 * is drawn after the next V blank and seen after the one that follows. Nobody waits for that here: the next frame begins at once, and one
 * that takes more than its two fields has what the one before it had to spare. With a wait, a frame 1 ms too long lasted a field more. */
static void
_send(void)
{
	cpu_perf_t time;

	_time_begin(&time);
	/* With no time to spare the chart goes on all the same, a block a frame. */
	if (_chart_on && chart_waits()) {
		(void)chart_work(_pictures[0]);
	}
	while ((int32_t)(view_fields - _shown) < (FIELDS_FRAME - 1)) {
		(void)_idle_work();
	}
	vdp2_sync_wait();
	(void)vdp1_sync_draw_wait((uint16_t)(draw_list_count_get() + DRAW_LIST_END_COUNT));
	if (_window_new) {
		_window_make();
	}
	draw_list_submit();

	/* No V blank between the two: the field it is taken at is the next one. */
	const uint32_t mask = cpu_intc_mask_get();

	cpu_intc_mask_set(15);
	vdp1_sync();
	_sent_x = _camera_x;
	_sent_y = _camera_y;
	_sent_chart = _chart_on;
	_sent_chart_x = _chart_x;
	_sent_chart_y = _chart_y;
	_sent_over = (_window_w == 0) && !_tabs_on && (_hud_on == VIEW_HUD_ORBS);
	_sent = SENT_WAITS;

	const uint32_t taken = view_fields + 1, fields __unused = taken - _shown;

	_shown = taken;
	cpu_intc_mask_set(mask);
	_time_end(&time, VIEW_WAIT);
	VIEW_COUNT(view_figures.fields[(fields < 8) ? fields : 7]++);
	VIEW_COUNT(view_figures.frames++);
}

/* For what isn't a level's frame. */
static void
_show(void)
{
	_send();
	_taken_wait();
}

void
view_chart_start(const chart_source_t *source)
{
	chart_start(source);
}

uint8_t *
view_arrow_dots(uint32_t direction)
{
	return (uint8_t *)(_arrow_dots + (direction * CHART_ARROW_SIZE));
}

void
view_chart_set(bool shown, int32_t x, int32_t y, int32_t at_x, int32_t at_y, uint32_t direction)
{
	_chart_on = shown;
	_chart_x = x - at_x;
	_chart_y = y - at_y;
	_arrow = direction;
	_arrow_x = at_x - (CHART_ARROW_WIDTH / 2);
	_arrow_y = at_y - (CHART_ARROW_HEIGHT / 2);
	chart_place(_chart_x, _chart_y);
}

uint32_t
view_shown_get(void)
{
	return _shown;
}

static cpu_job_id_t _job;

void
view_frame_start(void)
{
	static const cpu_job_t job = { .run = _draws_slave, .where = CPU_JOB_SLAVE };
	cpu_perf_t time;

	_time_begin(&time);
	texture_cache_frame_next(&_textures);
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
	if (_light_moved) {
		_time_begin(&time);
		_light_move(RING_ROWS);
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

	_taken_wait();
	_list_make();
	_thing_count = 0;
	_send();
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
	_light_moved = true;
	_light_row = 0;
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
	chart_colours_set(colours + (CHART_COLOURS * 16), palettes);
	memcpy(_lights, file + screen->lights, sizeof(_lights));
}

static void
_screens_init(void)
{
	static const page_plane_layout_t layout = {
		.copies = 1, .char_bytes = RING_BYTES + CHART_BYTES, .pages = PLANE_PAGES + CHART_PAGES, .cg_bank = CELLS_BANK, .pn_bank = NAMES_BANK,
		.tables_bank = PLANE_BANKS_ANY, .reserved = { [NAMES_BANK] = NAMES_BANK_KEPT },
		.cpu_banks = BANKS_ALL,
		.nbg = {
			{ .on = true, .colours = PLANE_BANKS_COLOURS_256, .priority = PRIORITY_MAP, .plane_size = VDP2_SCRN_PLANE_SIZE_2X1 },
			{ .on = true, .colours = PLANE_BANKS_COLOURS_16, .priority = PRIORITY_CHART_UNDER, .plane_size = VDP2_SCRN_PLANE_SIZE_2X1,
			    .map = { PLANE_PAGES, PLANE_PAGES, PLANE_PAGES, PLANE_PAGES } }
		}
	};

	vdp2_cram_mode_set(VDP2_CRAM_MODE_1);
	page_plane_set(&_plane, &layout);
	vdp2_cram_offset_set(VDP2_SCRN_NBG0, VDP2_CRAM_ADDR(0));
	vdp2_cram_offset_set(VDP2_SCRN_NBG1, VDP2_CRAM_ADDR(0));
	window_rect_set(WINDOW_W0, 0, 0, VIEW_WIDTH - 1, CHART_TOP);
	window_rect_set(WINDOW_W1, CHART_BETWEEN_LEFT, 0, VIEW_WIDTH - 1 - CHART_BETWEEN_LEFT, CHART_BETWEEN_TOP);

	const page_plane_copy_t * const plane = page_plane_copy_get(&_plane, PAGE_PLANE_SHOWN);

	_cells = plane->chars;
	_names = plane->page[0];
	_cell_first = plane->first_char;
	/* The chart's first two cells, which are clear, are one of the floor's. */
	_cell_clear = _cell_first + (RING_BYTES / 32);
	chart_init(_cells + (RING_BYTES / sizeof(uint32_t)), _cell_clear, plane->page[PLANE_PAGES], CHART_COLOURS);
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
	/* Table 0 is Janus's own. */
	vdp1_vram_partitions_set(LIST_TABLES - 1, PICTURES_SIZE + (VIEW_WIDTH * OVER_ROWS) + (2 * ORB_SIZE) +
	    (CHART_ARROWS * CHART_ARROW_SIZE) + DRAW_LIST_KEPT_SIZE(WINDOW_TABLES, 1) + DRAW_LIST_KEPT_SIZE(OVER_TABLES, 1), 0, 0);
	vdp1_vram_partitions_get(&vram);
	(void)draw_list_memory_init(_list_memory, LIST_TABLES);
	(void)texture_cache_init(&_textures, vram.texture_base, PICTURES_SIZE, _texture_records, TEXTURES, TEXTURES_KEPT);
	_window_dots = (uint32_t)vram.texture_base + PICTURES_SIZE;
	_tabs_dots = _window_dots + (VIEW_WIDTH * VIEW_WINDOW_HEIGHT);
	_hud_dots = _tabs_dots + (VIEW_WIDTH * VIEW_TABS_HEIGHT);
	_orb_dots = _hud_dots + (VIEW_WIDTH * VIEW_HUD_HEIGHT);
	memset((void *)_window_dots, 0, (VIEW_WIDTH * OVER_ROWS) + (2 * ORB_SIZE));

	_arrow_dots = _orb_dots + (2 * ORB_SIZE);

	const uint32_t runs = _arrow_dots + (CHART_ARROWS * CHART_ARROW_SIZE);

	draw_list_kept_init(&_window_run, runs, WINDOW_TABLES, 1);
	draw_list_kept_init(&_over_run, runs + DRAW_LIST_KEPT_SIZE(WINDOW_TABLES, 1), OVER_TABLES, 1);
	_window_make();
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
		vdp_sync_vblank_out_set(_list_taken, NULL);
	}
}

void
view_start(const uint8_t *screen)
{
	if (((const screen_t *)screen)->magic != SCREEN_MAGIC) {
		printf("not the screen\nEND\n");
		abort();
	}
	view_map_changed();
	_ahead_count = 0;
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
	draw_list_begin(NULL);
	for (int32_t i = 0; i < 4; i++) {
		const draw_list_sprite_t sprite = _sprite_make(_cut_dots + (uint32_t)(i * CUT_WIDTH * CUT_HEIGHT), CUT_WIDTH, CUT_HEIGHT,
		    (i & 1) * CUT_WIDTH, (i >> 1) * CUT_HEIGHT);

		(void)draw_list_sprite_add(&sprite, DEPTH_THINGS);
	}
	_show();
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
		_list_make();
		_show();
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
	_taken_wait();
	/* The map goes: nothing is left to do of it. */
	_light_moved = false;
	_ahead_count = 0;
	chart_start(NULL);
	_chart_on = false;
	view_window_set(0, 0, 0, 0);
	view_over_set(false, VIEW_HUD_NONE);
	/* An empty list, and the ones before it are done with: the pictures' memory is free. */
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	_thing_count = 0;
	for (uint32_t i = 0; i < 2; i++) {
		_things_place();
		_list_make();
		_show();
	}
	texture_cache_clear(&_textures);
	free(_micros);
	free(_blocks);
	free(_moved);
	free(_seen);
	_seen = NULL;
}

uint8_t *
view_idle_memory(uint32_t *size)
{
	*size = sizeof(_pictures);
	return _pictures[0];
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
	_remade_number = number;
	_remade++;
	_textures_sweep(true);
	if (_held_of[number] != HELD_NONE) {
		_held[_held_of[number]].table = NULL;
	}
}
