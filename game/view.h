/**
 *    Name:         view.h
 *    Description:  The game's picture at 640 x 448: the level as a plane of the VDP2 with its light in the cells' palettes, and what
 *                  stands on it as VDP1 sprites cut by the walls in front. It is told the level's tables and, each frame, what to
 *                  show and where; it knows nothing of the game.
 *    Version:      0.3.0
 *    Created:      26-12-2026
 *    Modified:     29-12-2026 (0.2.0: view_idle_memory);
 *                  01-01-2027 (0.3.0: the chart)
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdint.h>

#include "art.h"
#include "chart.h"

#ifdef __cplusplus
extern "C" {
#endif

#define VIEW_MAP		112	/* tiles a side; the tables are by x and then by y, the game's own */
#define VIEW_LEVELS		8
#define VIEW_COLOURS		256
#define VIEW_DARK		(VIEW_LEVELS - 1)
#define VIEW_THINGS		72
#define VIEW_NUMBERS		1536
/* A tile's light in the game is 0 to 15, 15 the darkest. */
#define VIEW_LEVEL(light)	((light) >> 1)
#define VIEW_WINDOW_HEIGHT	352
#define VIEW_TABS_HEIGHT	24
#define VIEW_HUD_HEIGHT		56
/* The orbs' pictures, over the HUD's sides: the last of their rows is the screen's. */
#define VIEW_ORB_WIDTH		112
#define VIEW_ORB_HEIGHT		136

/* What stands on a tile. The number tells a frame's from the last one's: two things at once can't have the same. */
typedef struct view_thing {
	const art_t *art;
	const art_animation_t *animation;
	const art_frame_t *frame;
	const uint8_t *table;		/* its colours, VIEW_COLOURS of them */
	int16_t left, top;		/* its tile's box in the plane, on the way included */
	uint16_t number;
	uint16_t order;			/* from the back to the front */
	uint8_t x, y;			/* the tile, for the walls in front */
} view_thing_t;

typedef struct view_map {
	const uint16_t *pieces;
	const uint8_t *light;
	const int8_t *specials;		/* the arch or the tree on a tile, from 1, or 0 */
	const int8_t *rooms;		/* the room a tile is of, */
	const bool *rooms_open;		/* and by room whether what is behind its walls is seen through them, */
	const uint8_t *properties;	/* where a piece's own bits say that it is one of those walls */
	uint8_t property_open;
	bool town;			/* the specials are drawn after the two rows of tiles that follow */
	uint32_t blocks_room;		/* the bytes of blocks that may go to low work RAM */
	uint16_t later_first, later_last;	/* the pieces that the map may have later, an open door's: their blocks are kept too */
} view_map_t;

/* What the last frames cost, in microseconds. */
typedef enum { VIEW_RING, VIEW_LIGHT, VIEW_PICTURES, VIEW_WAIT, VIEW_LIST, VIEW_DECODE, VIEW_CUT, VIEW_LOAD, VIEW_FIGURES } view_figure_t;

/* The disc to play counts none of it. */
#ifdef LOGIC_QUIET
#define VIEW_COUNT(...)	((void)0)
#else
#define VIEW_COUNT(...)	((void)(__VA_ARGS__))
#endif

typedef struct view_figures {
	struct {
		uint32_t sum, count, worst;
	} times[VIEW_FIGURES];
	uint32_t frames, things, things_worst, pictures, pictures_worst, dots, no_room, parts, parts_late, names;
	uint32_t fields[8];		/* frames by how many fields each was on the screen */
	uint32_t units_worst;		/* of the characters' memory, 1 KB each, that a frame's things had */
} view_figures_t;

extern view_figures_t view_figures;
extern volatile uint32_t view_fields;
/* The field that the last frame ended is taken at, which may be still to come. */
extern uint32_t view_shown_get(void);

/* A level's .TIL already in memory. The blocks of the pieces the map has go to low work RAM, as far as there is room; the ones that don't
 * fit, and those of later_first to later_last, are packed at the file's start, and the rest of the file is free after. Returns the bytes
 * that are still used. */
extern uint32_t view_tiles_open(uint8_t *tiles, const view_map_t *map);
/* Then, the level's SCREEN*.BIN already in memory: it is only copied from, and its place is free after. */
extern void view_start(const uint8_t *screen);
/* The level goes: nothing stays on the screen, and nothing of what view_start() was given is read any more. */
extern void view_stop(void);
/* The plain colours' tables, VIEW_LEVELS of them. */
extern const uint8_t *view_lights(void);
/* A tile's box in the plane. */
extern int32_t view_left(int32_t x, int32_t y);
extern int32_t view_top(int32_t x, int32_t y);
/* The view's middle, in the plane. */
extern void view_camera_set(int32_t x, int32_t y);
/* The game has run: pieces and lights may be others. Told before view_frame_end(), the light is done in the time that frame has to spare. */
extern void view_map_changed(void);
/* A place for the next frame's thing, NULL when there is no more. */
extern view_thing_t *view_thing_add(void);
/* Starts the frame: the slave takes its pictures, and the level is drawn. Until its end the things and the map's pieces are read, but
 * the game may run: a door that opens meanwhile is the next frame's. */
extern void view_frame_start(void);
/* Finishes it with the slave and sends it, to be shown two fields after the last one at the soonest: it doesn't wait for that. */
extern void view_frame_end(void);
/* Memory in high work RAM that the view has no use for before its first frame, for the title's and the notices' lists. */
uint8_t *view_idle_memory(uint32_t *size);
/* The pictures of thing `number` were made from bytes that are others now. It is always the same one: the hero, whose art changes. */
extern void view_pictures_drop(uint32_t number);
extern void view_text(uint32_t column, uint32_t row, const char *text);
/* The HUD, a plane of 640 x VIEW_HUD_HEIGHT dots over the bottom of the view, where dot 0 is clear: the 8 x 8 parts whose bit is set, bit x
 * of row y. And the sections' line, one of 640 x VIEW_TABS_HEIGHT over the window. */
extern void view_hud_put(const uint8_t *dots, const uint32_t cells[VIEW_HUD_HEIGHT / 8][3]);
extern void view_tabs_put(const uint8_t *dots, const uint32_t cells[VIEW_TABS_HEIGHT / 8][3]);
/* How the HUD is shown: its plane as it is, which is for under a window, or the two orbs with the plane's spell and belt between them and
 * its words over the belt, or those without the words. */
typedef enum { VIEW_HUD_NONE, VIEW_HUD_PLANE, VIEW_HUD_ORBS, VIEW_HUD_ORBS_ALONE } view_hud_t;
extern void view_over_set(bool tabs, view_hud_t hud);
/* The orb 0's or 1's dots, VIEW_ORB_WIDTH x VIEW_ORB_HEIGHT, in the VDP1's memory. */
extern uint8_t *view_orb_dots(uint32_t orb);
/* The picture of a level's loading, a CUTn.BIN (tools/packcut.py), over the whole screen, after view_stop: `file` is only copied from.
 * It stays there, view_start included, until view_cut_end. Whatever was in the window is lost. */
extern void view_cut(const uint8_t *file);
/* Its bar, up to `part` of `whole`. */
extern void view_cut_bar(uint32_t part, uint32_t whole);
/* The map is seen with the next frame. Nothing if there was no picture. */
extern void view_cut_end(void);
/* The level's map over the view (chart.h), from its first frame on; it is drawn in the time that frames have to spare. */
extern void view_chart_start(const chart_source_t *source);
/* The hero's arrow for a direction, CHART_ARROW_WIDTH x CHART_ARROW_HEIGHT dots in the VDP1's memory. */
extern uint8_t *view_arrow_dots(uint32_t direction);
/* Whether the next frame shows it, and where: its dot `x`, `y`, where the hero is, at `at_x`, `at_y` of the screen, and the way he looks. */
extern void view_chart_set(bool shown, int32_t x, int32_t y, int32_t at_x, int32_t at_y, uint32_t direction);
/* The window over the view, a plane of 640 x VIEW_WINDOW_HEIGHT dots in the VDP1's memory where dot 0 is
 * clear, and the part of it that is shown: w = 0, none. */
extern uint8_t *view_window_dots(void);
extern void view_window_set(int32_t x, int32_t y, int32_t w, int32_t h);

#ifdef __cplusplus
}
#endif
