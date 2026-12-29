/**
 *    Name:         bitmap.c
 *    Description:  bitmap.h's work.
 *    Version:      0.2.0
 *    Created:      27-12-2026 (out of title.c)
 *    Modified:     29-12-2026 (0.2.0: on Janus's planes, list and sprite memory, and no longer by hand)
 *    Author:       Sebastian Toyos
 */
#include <assert.h>
#include <string.h>

#include <janus.h>
#include <draw_list.h>
#include <scroll_plane.h>
#include <sprite_vram.h>

#include "bitmap.h"

#define PRIORITY_BITMAP		1
#define PRIORITY_SPRITES	2
#define SPRITE_REGISTERS	8	/* the priorities a sprite's dot can name (ST-058-R2 section 9.1) */
#define BANKS_ALL		0xF

static plane_layer_t _layer;
static void *_list_memory;
static uint32_t _list_size;

void
bitmap_fields_wait(uint32_t fields)
{
	for (uint32_t i = 0; i < fields; i++) {
		vdp2_sync();
		vdp2_sync_wait();
	}
}

void
bitmap_copy(uint32_t to, const uint8_t *from, uint32_t size)
{
	volatile uint32_t *out = (volatile uint32_t *)(uintptr_t)to;
	const uint32_t *in = (const uint32_t *)(uintptr_t)from;

	for (uint32_t i = 0; i < ((size + 3) / 4); i++) {
		*out++ = *in++;
	}
}

void
bitmap_fill(uint32_t to, uint32_t value, uint32_t size)
{
	volatile uint32_t *out = (volatile uint32_t *)(uintptr_t)to;

	for (uint32_t i = 0; i < (size / 4); i++) {
		*out++ = value;
	}
}

/* No plane, and every timing of the VDP2's memory the CPU's. */
static void
_planes_leave(void)
{
	static const plane_layer_config_t config = { .cram_count = BITMAP_COLOURS, .cpu_banks = BANKS_ALL };

	plane_layer_set(&_layer, NULL, 0, &config);
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
}

static void
_sprites_priority_set(uint8_t priority)
{
	for (uint32_t i = 0; i < SPRITE_REGISTERS; i++) {
		vdp2_sprite_priority_set((vdp2_sprite_register_t)i, priority);
	}
}

void
bitmap_start(void)
{
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_DOUBLE, VDP2_TVMD_HORZ_HIRESO_A, VDP2_TVMD_VERT_224);
	vdp2_cram_mode_set(VDP2_CRAM_MODE_1);
	_planes_leave();
	bitmap_fields_wait(1);
}

uint32_t
bitmap_set(const uint16_t colours[BITMAP_COLOURS])
{
	static const plane_layer_config_t config = { .cram_count = BITMAP_COLOURS };
	static plane_t plane;

	/* The layer keeps a pointer to the plane, but its colours are read now. The back screen's colour, the last word of the VDP2's
	 * memory, is in the bit map's last row, which is cleared with it: black, as it was. */
	plane = (plane_t){ .screen = VDP2_SCRN_NBG0, .colours = PLANE_BANKS_COLOURS_256, .bitmap = true, .picture_width = SCREEN_WIDTH,
	    .picture_height = SCREEN_HEIGHT, .palettes = colours, .palette_count = 1, .priority = PRIORITY_BITMAP, .pn_bank = PLANE_BANKS_ANY,
	    .cg_bank = 0 };
	plane_layer_set(&_layer, &plane, 1, &config);
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	return (uint32_t)plane_vram_get(&_layer, VDP2_SCRN_NBG0);
}

void
bitmap_leave(void)
{
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 0);
	bitmap_fields_wait(2);
	_planes_leave();
	bitmap_fields_wait(1);
	bitmap_fill(VDP2_VRAM_ADDR(0, 0), 0, BITMAP_PITCH * SCREEN_HEIGHT);
}

void
bitmap_list_memory_set(void *memory, uint32_t size)
{
	_list_memory = memory;
	_list_size = size;
}

void
bitmap_sprites_room(uint32_t commands, uint32_t size, uint32_t tables)
{
	/* The list has its first tables and its end beside the sprites; its table 0 is Janus's, which wants one more even for no list. */
	const uint32_t all = (commands != 0) ? (commands + DRAW_LIST_PREAMBLE_COUNT + DRAW_LIST_END_COUNT - 1) : 1;

	if (commands == 0) {
		draw_list_deinit();
	}
	vdp1_vram_partitions_set(all, size, 0, tables);
	if (commands != 0) {
		assert(BITMAP_LIST_SIZE(commands) <= _list_size);
		(void)draw_list_memory_init(_list_memory, (uint16_t)(all + 1));
	}
	if (size != 0) {
		const int cut = sprite_vram_init(BITMAP_BLOCK);

		assert(cut == 0);
		(void)cut;
	} else {
		sprite_vram_deinit();
	}
}

void
bitmap_sprites_set(void)
{
	vdp1_env_t env;

	_sprites_priority_set(PRIORITY_SPRITES);
	vdp2_cram_offset_set(VDP2_SCRN_SPRITE, VDP2_CRAM_ADDR(BITMAP_SPRITE_COLOURS));

	/* As game/view.c's: eight bits a dot, which the 640-dot modes' frame buffer has (ST-013-R3 Table 4.2). */
	vdp1_env_default_init(&env);
	env.bpp = VDP1_ENV_BPP_8;
	env.color_mode = VDP1_ENV_COLOR_MODE_PALETTE;
	env.sprite_type = 0xC;
	env.erase_color = RGB1555(0, 0, 0, 0);
	env.erase_points[0] = (int16_vec2_t){ .x = 0, .y = 0 };
	env.erase_points[1] = (int16_vec2_t){ .x = SCREEN_WIDTH - 1, .y = SCREEN_HEIGHT - 1 };
	vdp1_env_set(&env);
}

void
bitmap_sprites_leave(void)
{
	_sprites_priority_set(0);
	vdp2_cram_offset_set(VDP2_SCRN_SPRITE, VDP2_CRAM_ADDR(0));
	draw_list_begin(NULL);
	bitmap_list_send();
	/* The list's own memory goes too: the game has use for it. */
	bitmap_sprites_room(0, 0, 0);
}

void
bitmap_sprite_add(uint32_t dots, uint32_t width, uint32_t height, int32_t x, int32_t y)
{
	/* No end code: 0xFF would be one (ST-013-R3 6.4), and tools/packtitle.py writes none anyway. */
	const draw_list_sprite_t sprite = { .form = DRAW_LIST_FORM_NORMAL, .points = { { .x = (int16_t)x, .y = (int16_t)y } }, .char_base = dots,
	    .width = (uint16_t)width, .height = (uint16_t)height,
	    .draw_mode = { .color_mode = VDP1_CMDT_CM_CB_256, .end_code_disable = 1 } };

	(void)draw_list_sprite_add(&sprite, 0);
}

void
bitmap_list_send(void)
{
	(void)vdp1_sync_draw_wait((uint16_t)(draw_list_count_get() + DRAW_LIST_END_COUNT));
	draw_list_submit();
	vdp1_sync();
	vdp1_sync_wait();
}
