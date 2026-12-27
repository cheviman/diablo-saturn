/**
 *    Name:         bitmap.c
 *    Description:  bitmap.h's work.
 *    Version:      0.1.0
 *    Created:      27-12-2026 (out of title.c)
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <string.h>

#include <janus.h>
#include <plane_banks.h>

#include "bitmap.h"

#define SPRITE_PALETTE		256	/* the sprites' colours in colour RAM, after the picture's */

static vdp1_cmdt_t _list[BITMAP_COMMANDS] __aligned(32);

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

/* The cycle patterns for the bit map, or with no screen all of them to the CPU. */
static bool
_banks_set(bool bitmap)
{
	plane_banks_screens_t screens;
	plane_banks_plan_t plan;

	memset(&screens, 0, sizeof(screens));
	screens.hires = true;
	screens.vcs_bank = PLANE_BANKS_NONE;
	if (bitmap) {
		screens.nbg[0] = (plane_banks_screen_t){ .on = true, .bitmap = true, .colours = PLANE_BANKS_COLOURS_256, .reduction = 1,
		    .cg_size = BITMAP_BYTES, .pn_bank = PLANE_BANKS_ANY, .cg_bank = 0 };
	} else {
		screens.cpu_banks = 0xF;
	}

	const plane_banks_fail_t fail = plane_banks_set(&screens, &plan);

	if (fail.lack != PLANE_BANKS_FED) {
		printf("bitmap: the banks' plan: %d, %d\n", fail.lack, fail.which);
		return false;
	}
	return true;
}

void
bitmap_start(void)
{
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_DOUBLE, VDP2_TVMD_HORZ_HIRESO_A, VDP2_TVMD_VERT_224);
	vdp2_cram_mode_set(VDP2_CRAM_MODE_1);
	(void)_banks_set(false);
	bitmap_fields_wait(1);
}

bool
bitmap_set(void)
{
	const vdp2_scrn_bitmap_format_t format = {
		.scroll_screen = VDP2_SCRN_NBG0,
		.ccc = VDP2_SCRN_CCC_PALETTE_256,
		.bitmap_size = VDP2_SCRN_BITMAP_SIZE_1024X512,
		.palette_base = VDP2_CRAM_ADDR(0),
		.bitmap_base = VDP2_VRAM_ADDR(0, 0)
	};

	if (!_banks_set(true)) {
		return false;
	}
	vdp2_scrn_bitmap_format_set(&format);
	vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, 0);
	vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, 0);
	vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 1);
	return true;
}

void
bitmap_leave(void)
{
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 0);
	bitmap_fields_wait(2);
	if (_banks_set(false)) {
		bitmap_fields_wait(1);
		bitmap_fill(VDP2_VRAM_ADDR(0, 0), 0, BITMAP_BYTES);
	}
}

void
bitmap_sprites_set(void)
{
	vdp1_env_t env;

	for (uint32_t i = 0; i < 8; i++) {
		vdp2_sprite_priority_set((vdp2_sprite_register_t)i, 2);
	}
	vdp2_cram_offset_set(VDP2_SCRN_SPRITE, VDP2_CRAM_ADDR(SPRITE_PALETTE));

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
	for (uint32_t i = 0; i < 8; i++) {
		vdp2_sprite_priority_set((vdp2_sprite_register_t)i, 0);
	}
	vdp2_cram_offset_set(VDP2_SCRN_SPRITE, VDP2_CRAM_ADDR(0));
	(void)bitmap_list_start();
	bitmap_list_send(BITMAP_LIST_FIRST);
}

void
bitmap_sprite_put(vdp1_cmdt_t *command, uint32_t dots, uint32_t width, uint32_t height, int32_t x, int32_t y)
{
	memset(command, 0, sizeof(*command));
	vdp1_cmdt_normal_sprite_set(command);
	/* No end code: 0xFF would be one (ST-013-R3 6.4), and tools/packtitle.py writes none anyway. */
	vdp1_cmdt_draw_mode_set(command, (vdp1_cmdt_draw_mode_t){ .color_mode = VDP1_CMDT_CM_CB_256, .end_code_disable = 1 });
	vdp1_cmdt_char_base_set(command, dots);
	vdp1_cmdt_char_size_set(command, width, height);
	command->cmd_xa = x;
	command->cmd_ya = y;
}

vdp1_cmdt_t *
bitmap_list_start(void)
{
	memset(_list, 0, sizeof(_list));
	vdp1_cmdt_system_clip_coord_set(&_list[0]);
	vdp1_cmdt_vtx_system_clip_coord_set(&_list[0], (int16_vec2_t){ .x = SCREEN_WIDTH - 1, .y = SCREEN_HEIGHT - 1 });
	vdp1_cmdt_local_coord_set(&_list[1]);
	return _list;
}

void
bitmap_list_send(uint32_t count)
{
	vdp1_cmdt_end_set(&_list[count]);
	count++;
	(void)vdp1_sync_draw_wait((uint16_t)count);
	vdp1_sync_cmdt_put(_list, (uint16_t)count, 0);
	vdp1_sync_render();
	vdp1_sync();
	vdp1_sync_wait();
}
