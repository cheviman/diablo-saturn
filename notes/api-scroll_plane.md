# Public Types and Functions

## Types

**Line 119** — `typedef uint32_t plane_cell_t;`
A 32-bit map entry encoding tile index (bits 15–0), palette index (bits 23–16), and flags (bits 31–24). No prerequisite.

**Lines 148–227** — `typedef struct plane { ... } plane_t;`
Describes one NBG screen's plane: screen, colour depth, tile set, map, bit map, palettes, priority, fixed banks, and per-line effect flags. Must be fully populated before passing to `plane_layer_set`.

**Lines 230–248** — `typedef struct plane_layer_config { ... } plane_layer_config_t;`
Layout settings: colour RAM range, reserved bytes per bank, CPU banks, and the line scroll table bank. Must be ready before `plane_layer_set`.

**Lines 256–294** — `typedef struct plane_state { ... } plane_state_t;`
What the layer records for one plane: VRAM addresses, colour RAM region, pattern-name mode, page window, scroll position, zoom, and line scroll address. Filled by `plane_layer_set`.

**Lines 300–316** — `typedef struct plane_layer { ... } plane_layer_t;`
The full layer state: per-screen states, bank plan, display size, and cell scroll table. Filled by `plane_layer_set`; passed to every other function.

**Lines 323–335** — `typedef struct plane_lines { ... } plane_lines_t;`
A line scroll table descriptor: interval, and arrays of horizontal offsets, vertical offsets, and zoom increments. Must be populated before `plane_lines_set`.

## Functions

**Lines 362–363** — `extern void plane_layer_set(plane_layer_t *layer, const plane_t *planes, uint8_t count, const plane_layer_config_t *config);`
Places all planes in VRAM and colour RAM, builds pattern names, sets VDP2 registers. Call after setting the TV mode.

**Lines 380** — `extern void plane_scroll_set(plane_layer_t *layer, vdp2_scrn_t screen, fix16_t x, fix16_t y);`
Scrolls one plane to (x, y) dots and streams new map tiles into the page. Call after `plane_layer_set`, typically in the vertical blank.

**Lines 402–403** — `extern void plane_map_update(plane_layer_t *layer, vdp2_scrn_t screen, uint16_t column, uint16_t row, uint16_t width, uint16_t height);`
Writes pattern names for a changed box of map entries. Call after `plane_layer_set` and after modifying `plane_t.map`.

**Line 419** — `extern void plane_zoom_set(plane_layer_t *layer, vdp2_scrn_t screen, fix16_t x, fix16_t y);`
Sets the coordinate increments (ZMXIN/ZMYIN) for NBG0 or NBG1. Call after `plane_layer_set`.

**Line 435** — `extern void plane_lines_set(plane_layer_t *layer, vdp2_scrn_t screen, const plane_lines_t *lines);`
Writes and enables a line scroll table, or disables it with NULL. Call after `plane_layer_set`, in the vertical blank.

**Line 452** — `extern void plane_columns_set(plane_layer_t *layer, vdp2_scrn_t screen, const fix16_t *values);`
Writes vertical cell scroll values (width/8+1 entries). Call after `plane_layer_set`.

**Line 468** — `extern void plane_mosaic_set(plane_layer_t *layer, uint8_t screens, uint8_t h, uint8_t v);`
Sets the mosaic block size for the given screens. Call after `plane_layer_set`.

**Line 481** — `extern vdp2_vram_t plane_vram_get(const plane_layer_t *layer, vdp2_scrn_t screen);`
Returns the VDP2 address of the screen's character data or bit map top-left. Call after `plane_layer_set`.

**Line 498** — `extern bool plane_layer_usage_add(const plane_layer_t *layer);`
Registers the layer's VRAM pieces with vdp2/usage.h. Call after `plane_layer_set` and after each reconfiguration.

---

## Minimal Example

A 256-colour cell plane on NBG0, two-word pattern names (special priority set on one cell forces two-word mode), 2×1 pages (64×32 tiles map), 640×448 interlaced, scrolled every frame.

```c
#include <vdp2/scrn.h>
#include <vdp2/vdp2.h>
#include <gamemath/fix16.h>
#include "scroll_plane.h"

/* 2x1 pages: 64 tiles across, 32 tiles down (each 16x16 dots, so 1024 x 512 dots of map). */
#define MAP_W  64
#define MAP_H  32

static plane_cell_t map[MAP_W * MAP_H];
static uint8_t tiles[256 * 32]; /* 256 tiles, 20H bytes each at 256 colours */
static uint16_t palettes[256];  /* one palette of 256 colours */

static const plane_t plane = {
	.screen       = VDP2_SCRN_NBG0,
	.colours      = PLANE_BANKS_COLOURS_256,
	.tiles        = tiles,
	.tile_count   = 256,
	.big          = true,
	.map          = map,
	.map_width    = MAP_W,
	.map_height   = MAP_H,
	.palettes     = palettes,
	.palette_count = 1,
	.priority     = 3,
	.pn_bank      = PLANE_BANKS_ANY,
	.cg_bank      = PLANE_BANKS_ANY,
};

static plane_layer_t layer;

void scroll_plane_example(void)
{
	fix16_t x = 0, y = 0;

	/* Two-word names: set the special priority bit on one cell. */
	for (int i = 0; i < MAP_W * MAP_H; i++)
		map[i] = PLANE_CELL(0, 0, 0);
	map[0] = PLANE_CELL(0, 0, PLANE_SPECIAL_PRIORITY);

	/* 640 x 448, interlaced. */
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_NONE,
	    VDP2_TVMD_HORZ_NORMAL_A, VDP2_TVMD_VERT_224);

	plane_layer_set(&layer, &plane, 1, &PLANE_LAYER_CONFIG_DEFAULT);

	while (true) {
		vdp2_sync();
		vdp2_sync_wait();
		x += FIX16(2.0);
		y += FIX16(1.0);
		plane_scroll_set(&layer, VDP2_SCRN_NBG0, x, y);
	}
}
```