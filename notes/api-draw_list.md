## Public Types and Functions

| Line | Declaration | Purpose |
|------|-------------|---------|
| 82–89 | `typedef enum draw_list_mode { DRAW_LIST_MODE_STOP, DRAW_LIST_MODE_REFUSE } draw_list_mode_t;` | Chooses what happens when the list is full or a coordinate is out of range: stop the program or refuse the add. Must be set before adds if the program wants the refuse behaviour. |
| 92–111 | `typedef struct draw_list_window { int16_vec2_t clip_ul; int16_vec2_t clip_lr; int16_vec2_t local; uint16_t far; } draw_list_window_t;` | A window's user clip, local coordinates and far depth limit. Passed to `draw_list_window_open` before adds that belong to that window. |
| 115–128 | `typedef enum draw_list_form { DRAW_LIST_FORM_NORMAL, DRAW_LIST_FORM_SCALED_ZOOM, DRAW_LIST_FORM_SCALED_CORNERS, DRAW_LIST_FORM_DISTORTED, DRAW_LIST_FORM_COUNT } draw_list_form_t;` | How a sprite is placed on screen. Set in `draw_list_sprite_t` before calling `draw_list_sprite_add`. |
| 131–172 | `typedef struct draw_list_sprite { draw_list_form_t form; vdp1_cmdt_zoom_point_t zoom_point; int16_vec2_t points[4]; vdp1_vram_t char_base; uint16_t width; uint16_t height; vdp1_cmdt_char_flip_t flip; vdp1_cmdt_draw_mode_t draw_mode; uint16_t color_bank; vdp1_vram_t lut_base; vdp1_vram_t gouraud_base; } draw_list_sprite_t;` | A sprite: form, vertices, character VRAM address, size, draw mode and colour. Passed to `draw_list_sprite_add` after `draw_list_begin`. |
| 175–184 | `typedef enum draw_list_shape_kind { DRAW_LIST_SHAPE_POLYGON, DRAW_LIST_SHAPE_POLYLINE, DRAW_LIST_SHAPE_LINE, DRAW_LIST_SHAPE_KIND_COUNT } draw_list_shape_kind_t;` | What kind of shape: polygon, polyline, or line. Set in `draw_list_shape_t`. |
| 187–201 | `typedef struct draw_list_shape { draw_list_shape_kind_t kind; int16_vec2_t points[4]; uint16_t color; vdp1_cmdt_draw_mode_t draw_mode; vdp1_vram_t gouraud_base; } draw_list_shape_t;` | A shape drawn without a character. Passed to `draw_list_shape_add` after `draw_list_begin`. |
| 211 | `void draw_list_init(void);` | Cuts the list's tables in work RAM for the VDP1 command table region. Must be called once at startup, and again after any `vdp1_vram_partitions_set`. |
| 221 | `uint16_t draw_list_capacity_get(void);` | Returns how many tables the list can hold (preamble and end included). Must be called after `draw_list_init`. |
| 232 | `void draw_list_mode_set(draw_list_mode_t mode);` | Sets the mode for a full list or out-of-range coordinate. `draw_list_init` keeps the current mode; call before adds to change it. |
| 244 | `draw_list_mode_t draw_list_mode_get(void);` | Returns the mode in force. Call any time after `draw_list_init`. |
| 257 | `void draw_list_begin(const vdp1_env_coords_t *coords);` | Opens a frame's list with the preamble; waits for the previous transfer. Must be called after `draw_list_init` and before any add or window open. Pass `NULL` to take coordinates from the display mode in force. |
| 280 | `bool draw_list_window_open(const draw_list_window_t *window);` | Opens a window for the tables that follow. Must be called after `draw_list_begin` (or after another window open) and before adds that belong to the new window. |
| 303 | `bool draw_list_sprite_add(const draw_list_sprite_t *sprite, uint16_t depth);` | Adds one sprite table to the current window, sorted by depth. Must be called after `draw_list_begin` (and optionally `draw_list_window_open`). |
| 320 | `bool draw_list_shape_add(const draw_list_shape_t *shape, uint16_t depth);` | Adds one shape table to the current window, sorted by depth. Must be called after `draw_list_begin` (and optionally `draw_list_window_open`). |
| 331 | `uint16_t draw_list_count_get(void);` | Returns how many tables are in the list now. Call after `draw_list_begin` and adds. |
| 345 | `uint16_t draw_list_refused_get(void);` | Returns how many calls were refused since `draw_list_begin`. Call after adds in `DRAW_LIST_MODE_REFUSE`. |
| 358 | `void draw_list_submit(void);` | Sorts the last window, closes the list with the end, and puts it at table 0 for the VDP1. Must be called after `draw_list_begin` and all adds; followed by `vdp1_sync` and `vdp1_sync_wait`. |

## Minimal Example

```c
#include <draw_list.h>

/// 20 normal sprites, 256 colours (colour mode 0), sent every frame.
/// Assumes draw_list_init() was called once at startup and vdp1_env_set() configured the display.
void frame_draw_20_sprites(const draw_list_sprite_t *sprites)
{
	// sprites is an array of 20 draw_list_sprite_t, each with:
	//   .form      = DRAW_LIST_FORM_NORMAL
	//   .points    = { { x, y } }
	//   .char_base = (from sprite_vram_alloc)
	//   .width     = character width in dots
	//   .height    = character height in dots
	//   .draw_mode = colour mode 0, no user clip, no high-speed shrink
	draw_list_begin(NULL);
	for (int i = 0; i < 20; i++) {
		draw_list_sprite_add(&sprites[i], (uint16_t)i);
	}
	draw_list_submit();
}
```