/**
 *    Name:         title.c
 *    Description:  title.h's work. The picture is a bit map of 1024 x 512 in 256 colours on NBG0. The logo, the words and the
 *                  pentagrams are VDP1 sprites over it, so that the logo's frames change between fields and never tear: its 15
 *                  frames are unpacked into the cartridge at the start, and each is copied by the SCU's DMA into the one of two
 *                  places in the VDP1's memory that no list is drawing from. In double-density interlace the VDP1 draws its list
 *                  again every field (vdp1.h, vdp1_sync_draw_wait()). The data is tools/packtitle.py's TITLE.BIN.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <string.h>

#include <janus.h>
#include <bcl.h>
#include <cd-block.h>
#include <fade.h>
#include <fs/cd/cdfs.h>
#include <plane_banks.h>

#include "title.h"

#define UNCACHED		0x20000000UL

#define SCREEN_WIDTH		640
#define SCREEN_HEIGHT		448
#define BITMAP_PITCH		1024
/* What the bit map holds of the screen. Its last rows are never written: the back screen's colour is the last word of the VDP2's
 * memory (game/view.c's BACK_VRAM and src/title_main.c's), and it has to outlive this. */
#define BITMAP_BYTES		(BITMAP_PITCH * SCREEN_HEIGHT)

#define ROOM_LEAST		0x200000	/* what tools/packtitle.py checks the in-place unpacking against */
#define LOGO_FRAMES		15
#define FOCUS_FRAMES		8
#define SPRITES			(4 + FOCUS_FRAMES)
#define SPRITE_CONTINUE		0
#define SPRITE_NEW_GAME		1
#define SPRITE_PRESS		2
#define SPRITE_SHARE		3
#define SPRITE_FOCUS		4
#define FOCUS_HEIGHT		42
#define BLOCK_PICTURE		0
#define BLOCK_DOTS		1
#define BLOCK_LOGO		2
#define BLOCKS			(BLOCK_LOGO + LOGO_FRAMES)

#define SPRITE_PALETTE		256	/* the sprites' colours in colour RAM, after the picture's */
#define COMMANDS		16
/* Fields: the original's logo moves every 60 ms (DiabloUI's UiImageAnimatedClx), 4 fields are 67. */
#define LOGO_FIELDS		4
#define FADE_IN_FIELDS		32
#define FADE_OUT_FIELDS		20
#define BLINK_FIELDS		64	/* PRESS START's period, shown three quarters of it */
#define BLINK_SHOWN		48

#define BUTTONS_CHOOSE		(PERIPHERAL_DIGITAL_START | PERIPHERAL_DIGITAL_A | PERIPHERAL_DIGITAL_C)

/* TITLE.BIN's start, as tools/packtitle.py writes it. */
typedef struct header {
	char magic[4];
	uint16_t logo_x, logo_y, logo_left, logo_right, logo_height;
	uint16_t picture_height, black;
	uint16_t continue_y, new_game_y, press_y, share_y;
	uint16_t focus_left, focus_right;
	uint16_t sprites;
} header_t;

typedef struct sprite {
	uint32_t place;			/* in the dots block */
	uint16_t width, height;
} sprite_t;

typedef struct block {
	uint32_t place, packed, size;
} block_t;

typedef struct title {
	const header_t *header;
	const sprite_t *sprites;
	const uint8_t *logo;		/* the frames, unpacked in the cartridge */
	uint32_t frame_size;
	uint32_t dots;			/* the VDP1's memory: the words and pentagrams, */
	uint32_t places[2];		/* and the two places a logo frame is copied to */
	uint32_t upload_us;		/* the longest copy of a logo frame */
} title_t;

static vdp1_cmdt_t _list[COMMANDS] __aligned(32);

static void
_fields_wait(uint32_t fields)
{
	for (uint32_t i = 0; i < fields; i++) {
		vdp2_sync();
		vdp2_sync_wait();
	}
}

static void
_longs_copy(uint32_t to, const uint8_t *from, uint32_t size)
{
	volatile uint32_t *out = (volatile uint32_t *)(uintptr_t)to;
	const uint32_t *in = (const uint32_t *)(uintptr_t)from;

	for (uint32_t i = 0; i < ((size + 3) / 4); i++) {
		*out++ = *in++;
	}
}

static void
_longs_fill(uint32_t to, uint32_t value, uint32_t size)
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
		printf("title: the banks' plan: %d, %d\n", fail.lack, fail.which);
		return false;
	}
	return true;
}

/* Reads TITLE.BIN to the room's end and unpacks the logo's frames from its start, after the picture and the dots have gone from
 * there to the video memories. */
static bool
_load(title_t *title, uint8_t *room, uint32_t size)
{
	cdfs_path_entry_t entry;

	if ((size < ROOM_LEAST) || (cdfs_path_find("TITLE.BIN", &entry) != 0)) {
		return false;
	}

	const uint32_t sectors = (entry.size + 2047) & ~2047U;
	uint8_t * const file = room + ((size - sectors) & ~3U);

	if ((sectors > size) || (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)file | UNCACHED), entry.size) != 0)) {
		return false;
	}
	cpu_cache_purge();

	const header_t * const header = (const header_t *)file;

	if ((memcmp(header->magic, "TTL1", 4) != 0) || (header->sprites != SPRITES)) {
		return false;
	}

	const sprite_t * const sprites = (const sprite_t *)(header + 1);
	const block_t * const blocks = (const block_t *)(sprites + SPRITES);
	const uint16_t * const colours = (const uint16_t *)(blocks + BLOCKS);
	volatile uint16_t * const cram = (volatile uint16_t *)VDP2_CRAM_ADDR(0);

	/* The file's start is needed after the frames are over it: what of it stays is copied out. */
	static header_t header_kept;
	static sprite_t sprites_kept[SPRITES];
	static block_t blocks_kept[BLOCKS];

	header_kept = *header;
	memcpy(sprites_kept, sprites, sizeof(sprites_kept));
	memcpy(blocks_kept, blocks, sizeof(blocks_kept));
	title->header = &header_kept;
	title->sprites = sprites_kept;
	for (uint32_t i = 0; i < 512; i++) {
		cram[i] = colours[i];
	}

	/* The picture, over black. */
	const block_t *block = &blocks_kept[BLOCK_PICTURE];

	if ((block->size != ((uint32_t)SCREEN_WIDTH * header_kept.picture_height)) ||
	    (bcl_lz4_decompress(file + block->place, room, block->packed, block->size) != (int32_t)block->size)) {
		return false;
	}
	_longs_fill(VDP2_VRAM_ADDR(0, 0), header_kept.black * 0x01010101UL, BITMAP_BYTES);
	for (uint32_t y = 0; y < header_kept.picture_height; y++) {
		_longs_copy(VDP2_VRAM_ADDR(0, 0) + (y * BITMAP_PITCH), room + (y * SCREEN_WIDTH), SCREEN_WIDTH);
	}

	/* The words and the pentagrams, and after them the logo's two places. */
	block = &blocks_kept[BLOCK_DOTS];

	const uint32_t dots_size = (block->size + 7) & ~7U;

	title->frame_size = blocks_kept[BLOCK_LOGO].size;
	vdp1_vram_partitions_set(COMMANDS, dots_size + (2 * title->frame_size), 0, 0);

	vdp1_vram_partitions_t vram;

	vdp1_vram_partitions_get(&vram);
	title->dots = (uint32_t)vram.texture_base;
	title->places[0] = title->dots + dots_size;
	title->places[1] = title->places[0] + title->frame_size;
	if (bcl_lz4_decompress(file + block->place, room, block->packed, block->size) != (int32_t)block->size) {
		return false;
	}
	_longs_copy(title->dots, room, block->size);

	for (uint32_t i = 0; i < LOGO_FRAMES; i++) {
		block = &blocks_kept[BLOCK_LOGO + i];
		if ((block->size != title->frame_size) ||
		    (bcl_lz4_decompress(file + block->place, room + (i * title->frame_size), block->packed, block->size) !=
			(int32_t)block->size)) {
			return false;
		}
	}
	title->logo = room;
	return true;
}

static void
_logo_copy(title_t *title, uint32_t frame, uint32_t place)
{
	const scu_dma_level_t level = scu_dma_level_unused_get();
	cpu_perf_t time;

	cpu_perf_start(&time);
	scu_dma_transfer(level, (void *)title->places[place], title->logo + (frame * title->frame_size), title->frame_size);
	scu_dma_transfer_wait(level);
	cpu_perf_stop(&time);

	const uint32_t us = cpu_perf_us_get(&time);

	title->upload_us = (us > title->upload_us) ? us : title->upload_us;
}

/* A character of 256 colours as a sprite; 0 is transparent. */
static void
_sprite_put(vdp1_cmdt_t *command, uint32_t dots, uint32_t width, uint32_t height, int32_t x, int32_t y)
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

static void
_named_put(const title_t *title, vdp1_cmdt_t *command, uint32_t n, int32_t x, int32_t y)
{
	const sprite_t * const sprite = &title->sprites[n];

	_sprite_put(command, title->dots + sprite->place, sprite->width, sprite->height, x, y);
}

/* A line of words in the middle of the screen, about y. */
static void
_line_put(const title_t *title, vdp1_cmdt_t *command, uint32_t n, int32_t y)
{
	_named_put(title, command, n, (SCREEN_WIDTH - title->sprites[n].width) / 2, y - (title->sprites[n].height / 2));
}

static void
_list_start(void)
{
	memset(_list, 0, sizeof(_list));
	vdp1_cmdt_system_clip_coord_set(&_list[0]);
	vdp1_cmdt_vtx_system_clip_coord_set(&_list[0], (int16_vec2_t){ .x = SCREEN_WIDTH - 1, .y = SCREEN_HEIGHT - 1 });
	vdp1_cmdt_local_coord_set(&_list[1]);
}

static void
_list_send(uint32_t count)
{
	vdp1_cmdt_end_set(&_list[count]);
	count++;
	(void)vdp1_sync_draw_wait((uint16_t)count);
	vdp1_sync_cmdt_put(_list, (uint16_t)count, 0);
	vdp1_sync_render();
	vdp1_sync();
	vdp1_sync_wait();
}

static void
_list_show(const title_t *title, bool kept, uint32_t choice, uint32_t place, uint32_t spin, bool press)
{
	const header_t * const header = title->header;
	uint32_t count = 2;

	_list_start();
	_sprite_put(&_list[count++], title->places[place], header->logo_left, header->logo_height, header->logo_x, header->logo_y);
	_sprite_put(&_list[count++], title->places[place] + ((uint32_t)header->logo_left * header->logo_height), header->logo_right,
	    header->logo_height, header->logo_x + header->logo_left, header->logo_y);
	if (kept) {
		const int32_t y = ((choice == 0) ? header->continue_y : header->new_game_y) - (FOCUS_HEIGHT / 2);

		_line_put(title, &_list[count++], SPRITE_CONTINUE, header->continue_y);
		_line_put(title, &_list[count++], SPRITE_NEW_GAME, header->new_game_y);
		_named_put(title, &_list[count++], SPRITE_FOCUS + spin, header->focus_left, y);
		_named_put(title, &_list[count++], SPRITE_FOCUS + spin, header->focus_right, y);
	} else if (press) {
		_line_put(title, &_list[count++], SPRITE_PRESS, header->press_y);
	}
	_line_put(title, &_list[count++], SPRITE_SHARE, header->share_y);
	_list_send(count);
}

static void
_video_set(void)
{
	vdp2_scrn_bitmap_format_t format = {
		.scroll_screen = VDP2_SCRN_NBG0,
		.ccc = VDP2_SCRN_CCC_PALETTE_256,
		.bitmap_size = VDP2_SCRN_BITMAP_SIZE_1024X512,
		.palette_base = VDP2_CRAM_ADDR(0),
		.bitmap_base = VDP2_VRAM_ADDR(0, 0)
	};
	vdp1_env_t env;

	vdp2_scrn_bitmap_format_set(&format);
	vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, 0);
	vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, 0);
	vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 1);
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

/* Undoes what game/view.c doesn't set again: the screens, the sprites' colours' place, the colour offset and the VDP2's memory,
 * which it takes as clear where it hasn't written yet. */
static void
_video_leave(const fade_t *fade)
{
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	for (uint32_t i = 0; i < 8; i++) {
		vdp2_sprite_priority_set((vdp2_sprite_register_t)i, 0);
	}
	vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 0);
	vdp2_cram_offset_set(VDP2_SCRN_SPRITE, VDP2_CRAM_ADDR(0));
	if (fade != NULL) {
		fade_stop(fade);
		vdp2_scrn_coff_rgb_set(VDP2_SCRN_COFF_A, &FADE_RGB_NONE);
	}
	_list_start();
	_list_send(2);
	_fields_wait(2);
	if (_banks_set(false)) {
		_fields_wait(1);
		_longs_fill(VDP2_VRAM_ADDR(0, 0), 0, BITMAP_BYTES);
	}
}

static uint32_t
_held(void)
{
	smpc_peripheral_digital_t pad;

	smpc_peripheral_process();
	smpc_peripheral_digital_port(1, &pad);
	return pad.connected ? pad.pressed.raw : 0;
}

bool
title_run(bool kept, uint8_t *room, uint32_t size)
{
	static title_t title;
	cpu_perf_t time;
	fade_t fade;

	memset(&title, 0, sizeof(title));
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_DOUBLE, VDP2_TVMD_HORZ_HIRESO_A, VDP2_TVMD_VERT_224);
	vdp2_cram_mode_set(VDP2_CRAM_MODE_1);
	/* The CPU gets every timing while the bit map is written. */
	(void)_banks_set(false);
	_fields_wait(1);

	cpu_perf_start(&time);
	if (!_load(&title, room, size)) {
		printf("title: no TITLE.BIN, or no room for it\n");
		_video_leave(NULL);
		return kept;
	}
	cpu_perf_stop(&time);
	printf("title: loaded in %lu ms\n", (unsigned long)(cpu_perf_us_get(&time) / 1000));

	if (!_banks_set(true)) {
		_video_leave(NULL);
		return kept;
	}
	_video_set();

	uint32_t choice = 0, place = 0, frame = 0, spin = 0, fields = 0, leaving = 0;
	bool press = true;
	/* A button that is down when the title comes up chooses nothing. */
	uint32_t before = 0xFFFF;

	_logo_copy(&title, 0, 0);
	_list_show(&title, kept, choice, place, spin, press);
	fade_start(&fade, VDP2_SCRN_NBG0 | VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, &FADE_RGB_BLACK, &FADE_RGB_NONE, FADE_IN_FIELDS);
	_fields_wait(2);
	vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0);

	while (true) {
		bool changed = false;

		_fields_wait(1);
		fields++;

		const bool fading = fade_step(&fade);

		if (leaving != 0) {
			if (!fading) {
				break;
			}
		} else {
			const uint32_t held = _held();
			const uint32_t pressed = held & ~before;

			before = held;
			if (kept && ((pressed & PERIPHERAL_DIGITAL_UP) != 0) && (choice != 0)) {
				choice = 0;
				changed = true;
			}
			if (kept && ((pressed & PERIPHERAL_DIGITAL_DOWN) != 0) && (choice != 1)) {
				choice = 1;
				changed = true;
			}
			if ((pressed & BUTTONS_CHOOSE) != 0) {
				leaving = 1;

				const vdp2_scrn_coff_rgb_t now = fade_offset_get(&fade, fade.step);

				fade_start(&fade, VDP2_SCRN_NBG0 | VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, &now, &FADE_RGB_BLACK,
				    FADE_OUT_FIELDS);
			}
		}

		const bool shown = (fields % BLINK_FIELDS) < BLINK_SHOWN;

		if (shown != press) {
			press = shown;
			changed = changed || !kept;
		}
		if ((fields % LOGO_FIELDS) == 0) {
			/* Into the place the list isn't drawing from, which then takes its turn. */
			frame = (frame + 1) % LOGO_FRAMES;
			place ^= 1;
			_logo_copy(&title, frame, place);
			spin = (spin + 1) % FOCUS_FRAMES;
			changed = true;
		}
		if (changed) {
			_list_show(&title, kept, choice, place, spin, press);
		}
	}

	_video_leave(&fade);
	printf("title: %lu fields, a logo frame copied in %lu us at the most\n", (unsigned long)fields, (unsigned long)title.upload_us);
	return kept && (choice == 0);
}
