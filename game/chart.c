/**
 *    Name:         chart.c
 *    Description:  chart.h's work. A walk costs nothing but two registers: what was drawn stays in the plane, which goes round, and only
 *                  the blocks that come in at an edge, and those with a big tile the hero has just seen, are drawn. Every line of the map
 *                  starts at a multiple of 8 dots across or 4 down, so its cells are few and come again and again: each different one is
 *                  kept once, for the whole level.
 *    Version:      0.1.0
 *    Created:      01-01-2027
 *    Author:       Sebastian Toyos
 */
#include <stdint.h>
#include <string.h>

#include "chart.h"

#define SCREEN_WIDTH		640
#define SCREEN_HEIGHT		448
#define PAGE_CELLS		64
#define PLANE_COLUMNS		((CHART_PAGES * PAGE_CELLS * 8) / CHART_BLOCK)
#define PLANE_ROWS		((PAGE_CELLS * 8) / CHART_BLOCK)
#define SCREEN_COLUMNS		((SCREEN_WIDTH / CHART_BLOCK) + 1)
#define SCREEN_ROWS		((SCREEN_HEIGHT / CHART_BLOCK) + 1)
#define BLOCK_CELLS		(CHART_BLOCK / 8)
#define BLOCK_NONE		0xFFFF
#define BLOCK_AT(dot)		((dot) >> 5)	/* CHART_BLOCK's, down for what is left of or above the chart too */
/* A block's number, and its place in the plane. */
#define BLOCK_NUMBER(x, y)	((uint16_t)((((uint32_t)(y) & 0xFF) << 8) | ((uint32_t)(x) & 0xFF)))
#define BLOCK_PLACE(x, y)	((((uint32_t)(y) % PLANE_ROWS) * PLANE_COLUMNS) + ((uint32_t)(x) % PLANE_COLUMNS))
#define BLOCKS			(PLANE_ROWS * PLANE_COLUMNS)
#define BLOCKS_BYTES		(BLOCKS * sizeof(uint16_t))

/* What a change in a big tile reaches: the lines of its neighbours are drawn by it too. tests/ui/chart_check.h proves it. */
#define REACH_X			64
#define REACH_Y			40

#define CELL_WORDS		8	/* 8 x 8 dots of 4 bits */
#define STATES_BYTES		(CHART_TILES * CHART_TILES * sizeof(uint16_t))
#define PLACES			2048	/* of the table that finds a cell by its dots, a power of two */
#define PLACES_BYTES		(PLACES * sizeof(uint16_t))
/* The first two characters are clear: one of this plane's 16 colours, and together one of 256 for the floor's dark (game/view.c). */
#define CELLS_FIRST		2
#define CELLS_MAX		((CHART_BYTES - BLOCKS_BYTES - STATES_BYTES - PLACES_BYTES) / (CELL_WORDS * sizeof(uint32_t)))
#define NAME_PALETTE		16	/* of a name of two words (ST-058-R2 section 4.6) */
#define STATES_A_LOOK		2	/* columns of big tiles looked at in a call with nothing to draw */

/* The map's colours (automap.cpp), from dot 1: the commonest first, for they are looked for one by one. */
static const uint8_t _colours[] = {
	200,		/* MapColorsDim */
	144,		/* MapColorsBright */
	251, 243,	/* what a shrine showed, dim and bright */
	170, 162,	/* and what another player did */
	154, 130, 148,	/* lava, water, acid */
	138,		/* the open pentagram */
	129		/* an item */
};

static const chart_source_t *_source;
static volatile uint32_t *_cells, *_names;
static volatile uint16_t *_blocks, *_states, *_places;	/* in the VDP2's memory, which is there to spare: the work RAMs are full */
static uint32_t _name_first, _cell_count;
static int32_t _left, _top;
static uint32_t _look;		/* the next column of big tiles to look at */
static bool _waits;

void
chart_init(volatile uint32_t *cells, uint32_t cell_first, volatile uint32_t *names, uint32_t palette)
{
	_cells = cells;
	_places = (volatile uint16_t *)((uintptr_t)cells + CHART_BYTES - PLACES_BYTES);
	_states = (volatile uint16_t *)((uintptr_t)_places - STATES_BYTES);
	_blocks = (volatile uint16_t *)((uintptr_t)_states - BLOCKS_BYTES);	/* the chart's block that each one of the plane has */
	_names = names;
	_name_first = cell_first | (palette << NAME_PALETTE);
	_source = NULL;
	for (uint32_t i = 0; i < (CELLS_FIRST * CELL_WORDS); i++) {
		_cells[i] = 0;
	}
	for (uint32_t i = 0; i < (CHART_PAGES * PAGE_CELLS * PAGE_CELLS); i++) {
		_names[i] = _name_first;
	}
}

void
chart_start(const chart_source_t *source)
{
	_source = source;
	_cell_count = CELLS_FIRST;
	_look = 0;
	_waits = false;
	for (uint32_t i = 0; i < BLOCKS; i++) {
		_blocks[i] = BLOCK_NONE;
	}
	for (uint32_t i = 0; i < ((STATES_BYTES + PLACES_BYTES) / sizeof(uint32_t)); i++) {
		((volatile uint32_t *)_states)[i] = 0;
	}
	for (uint32_t i = 0; i < (CHART_PAGES * PAGE_CELLS * PAGE_CELLS); i++) {
		_names[i] = _name_first;
	}
}

void
chart_colours_set(volatile uint16_t *to, const uint16_t *colours)
{
	for (uint32_t i = 0; i < sizeof(_colours); i++) {
		to[i + 1] = colours[_colours[i]];
	}
}

void
chart_place(int32_t left, int32_t top)
{
	_waits = _waits || (BLOCK_AT(left) != BLOCK_AT(_left)) || (BLOCK_AT(top) != BLOCK_AT(_top));
	_left = left;
	_top = top;
}

bool
chart_waits(void)
{
	return (_source != NULL) && _waits;
}

/* The big tiles that the hero has seen since the last look, or that are another: their blocks are drawn again. */
static void
_states_look(void)
{
	for (uint32_t n = STATES_A_LOOK; n != 0; n--) {
		volatile uint16_t *state = &_states[_look * CHART_TILES];

		for (uint32_t y = 0; y < CHART_TILES; y++, state++) {
			const uint16_t now = _source->state(_look, y);

			if (*state == now) {
				continue;
			}
			*state = now;

			const int32_t x0 = CHART_TILE_X((int32_t)_look, (int32_t)y) - REACH_X, y0 = CHART_TILE_Y((int32_t)_look, (int32_t)y) - REACH_Y;

			for (int32_t row = BLOCK_AT(y0); row <= BLOCK_AT(y0 + (2 * REACH_Y)); row++) {
				for (int32_t column = BLOCK_AT(x0); column <= BLOCK_AT(x0 + (2 * REACH_X)); column++) {
					volatile uint16_t * const block = &_blocks[BLOCK_PLACE(column, row)];

					if (*block == BLOCK_NUMBER(column, row)) {
						*block = BLOCK_NONE;
					}
				}
			}
			_waits = true;
		}
		_look = (_look == (CHART_TILES - 1)) ? 0 : (_look + 1);
	}
}

/* A line of 8 dots in the plane's 16 colours. */
static uint32_t
_line_make(const uint8_t *dots)
{
	uint32_t line = 0;

	if ((((const uint32_t *)dots)[0] | ((const uint32_t *)dots)[1]) == 0) {
		return 0;
	}
	for (uint32_t x = 0; x < 8; x++) {
		uint32_t dot = 0;

		if (dots[x] != 0) {
			/* //? One that isn't in the list would be the last: the map has no other. */
			while ((dot < (sizeof(_colours) - 1)) && (_colours[dot] != dots[x])) {
				dot++;
			}
			dot++;
		}
		line = (line << 4) | dot;
	}
	return line;
}

/* The character with these dots: the one there is, or a new one. */
static uint32_t
_cell_find(const uint32_t *lines)
{
	uint32_t hash = 0;

	for (uint32_t i = 0; i < CELL_WORDS; i++) {
		hash = ((hash << 5) | (hash >> 27)) + lines[i];
	}
	if (hash == 0) {
		uint32_t any = 0;

		for (uint32_t i = 0; i < CELL_WORDS; i++) {
			any |= lines[i];
		}
		if (any == 0) {
			return 0;
		}
	}
	hash ^= hash >> 16;
	hash ^= hash >> 7;
	for (uint32_t place = hash % PLACES;; place = (place + 1) % PLACES) {
		const uint32_t cell = _places[place];
		volatile uint32_t *to = _cells + (((cell == 0) ? _cell_count : cell) * CELL_WORDS);
		uint32_t i = 0;

		if (cell != 0) {
			while ((i < CELL_WORDS) && (to[i] == lines[i])) {
				i++;
			}
			if (i == CELL_WORDS) {
				return cell;
			}
			continue;
		}
		if (_cell_count == CELLS_MAX) {
			return 0;
		}
		for (; i < CELL_WORDS; i++) {
			to[i] = lines[i];
		}
		_places[place] = (uint16_t)_cell_count;
		return _cell_count++;
	}
}

static void
_block_draw(uint8_t *dots, int32_t column, int32_t row)
{
	const uint32_t x = ((uint32_t)column % PLANE_COLUMNS) * BLOCK_CELLS, y = ((uint32_t)row % PLANE_ROWS) * BLOCK_CELLS;
	volatile uint32_t *name = _names + ((x / PAGE_CELLS) * (PAGE_CELLS * PAGE_CELLS)) + (y * PAGE_CELLS) + (x % PAGE_CELLS);

	memset(dots, 0, CHART_BLOCK * CHART_BLOCK);
	_source->draw(dots, column * CHART_BLOCK, row * CHART_BLOCK);
	for (uint32_t down = 0; down < BLOCK_CELLS; down++, name += PAGE_CELLS) {
		for (uint32_t across = 0; across < BLOCK_CELLS; across++) {
			const uint8_t *from = dots + (down * 8 * CHART_BLOCK) + (across * 8);
			uint32_t lines[CELL_WORDS];

			for (uint32_t i = 0; i < CELL_WORDS; i++, from += CHART_BLOCK) {
				lines[i] = _line_make(from);
			}
			name[across] = _name_first + _cell_find(lines);
		}
	}
}

bool
chart_work(uint8_t *scratch)
{
	if (_source == NULL) {
		return false;
	}
	if (!_waits) {
		_states_look();
	}
	if (!_waits) {
		return false;
	}

	const int32_t column = BLOCK_AT(_left), row = BLOCK_AT(_top);

	/* From the middle's row outwards: a map that is opened is seen first where the hero is. */
	for (int32_t n = 0; n < SCREEN_ROWS; n++) {
		const int32_t y = row + (SCREEN_ROWS / 2) + (((n & 1) == 0) ? (n / 2) : -((n + 1) / 2));

		for (int32_t x = column; x < (column + SCREEN_COLUMNS); x++) {
			volatile uint16_t * const block = &_blocks[BLOCK_PLACE(x, y)];

			if (*block != BLOCK_NUMBER(x, y)) {
				*block = BLOCK_NUMBER(x, y);
				_block_draw(scratch, x, y);
				return true;
			}
		}
	}
	_waits = false;
	return false;
}
