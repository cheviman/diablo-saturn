/**
 *    Name:         title.c
 *    Description:  title.h's work. The picture is bitmap.h's bit map. The logo, the words and the
 *                  pentagrams are VDP1 sprites over it, so that the logo's frames change between fields and never tear: its 15
 *                  frames are unpacked into the cartridge at the start, and each is copied by the SCU's DMA into the one of two
 *                  places in the VDP1's memory that no list is drawing from. In double-density interlace the VDP1 draws its list
 *                  again every field (vdp1.h, vdp1_sync_draw_wait()). The data is tools/packtitle.py's TITLE.BIN.
 *                  The options are lines of text, a sprite each, over the picture made dark by the VDP2's colour offset; they
 *                  take the logo's two places, which isn't seen meanwhile.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <janus.h>
#include <bcl.h>
#include <cd-block.h>
#include <fade.h>
#include <fs/cd/cdfs.h>

#include "bitmap.h"
#include "padart.h"
#include "title.h"

#define UNCACHED		0x20000000UL

#define ROOM_LEAST		0x200000	/* what tools/packtitle.py checks the in-place unpacking against */
#define LOGO_FRAMES		15
#define FOCUS_FRAMES		8
#define SPRITES			(4 + FOCUS_FRAMES + 3 + 1 + PADART_KEYS)
/* The menu's lines, in its order. */
#define SPRITE_CONTINUE		0
#define SPRITE_NEW_GAME		1
#define SPRITE_OPTIONS		2
#define SPRITE_SHARE		3
#define SPRITE_FOCUS		4
#define SPRITE_SPANISH		(SPRITE_FOCUS + FOCUS_FRAMES)	/* the menu's three again */
#define SPRITE_PAD		(SPRITE_SPANISH + 3)		/* and after it its keys, lit */
#define FOCUS_HEIGHT		42
#define BLOCK_PICTURE		0
#define BLOCK_DOTS		1
#define BLOCK_FONT		2
#define BLOCK_LOGO		3
#define BLOCKS			(BLOCK_LOGO + LOGO_FRAMES)

/* Fields: the original's logo moves every 60 ms (DiabloUI's UiImageAnimatedClx), 4 fields are 67. */
#define LOGO_FIELDS		4
#define FADE_IN_FIELDS		32
#define FADE_OUT_FIELDS		20

/* The options' lines: tools/packtitle.py checks that they fit in the logo's places. */
#define TEXT_WIDTH		440
#define TEXT_PITCH		30
#define TEXT_HEADING		46	/* from the heading's middle to the first line's */
#define TEXT_SPACING		1	/* dots between two letters */
#define TEXT_FOCUS_GAP		12
/* A page with the pad: it is at the left, and the lines beside it. */
#define PAD_LEFT		32
#define PAD_LINES_LEFT		324
#define PAD_LINES_WIDTH		280
#define TEXT_LINES		(1 + OPTIONS_ROWS)
#define GLYPH_FIRST		' '
#define GLYPHS_ASCII		95
#define GLYPHS			(GLYPHS_ASCII + 96)	/* and U+00A0 to U+00FF */
#define SHADES			32
/* What the picture is darkened by under the options, of 255. */
#define DIM			(-110)

#define BUTTONS_CHOOSE		(PERIPHERAL_DIGITAL_START | PERIPHERAL_DIGITAL_A | PERIPHERAL_DIGITAL_C)

/* TITLE.BIN's start, as tools/packtitle.py writes it. */
typedef struct header {
	char magic[4];
	uint16_t logo_x, logo_y, logo_left, logo_right, logo_height;
	uint16_t picture_height, black;
	uint16_t menu_y, menu_pitch, share_y;
	uint16_t focus_left[2], focus_right[2];	/* by language */
	uint16_t sprites;
	uint16_t font_height;
} header_t;

typedef struct sprite {
	uint32_t place;			/* in the dots block */
	uint16_t width, height;
} sprite_t;

typedef struct block {
	uint32_t place, packed, size;
} block_t;

/* The letters, in shades: a shade's colour is by the line's own table. 0 is nothing. */
typedef struct font {
	uint16_t columns[GLYPHS + 1];	/* where each letter's begin, and the end */
	uint8_t white[SHADES], gold[SHADES];
	uint8_t dots[];			/* letter by letter, each its width by the font's height */
} font_t;

/* What a line of the options shows now. */
typedef struct text_line {
	const char *label, *value;
	bool gold;
	uint32_t width;			/* of its dots' TEXT_WIDTH, the ones it is put in */
} text_line_t;

typedef struct title {
	const header_t *header;
	const sprite_t *sprites;
	const uint8_t *logo;		/* the frames, unpacked in the cartridge */
	uint32_t frame_size;
	uint32_t dots;			/* the VDP1's memory: the words and pentagrams, */
	uint32_t places[2];		/* and the two places a logo frame is copied to */
	bool spanish;
	font_t *font;			/* on the heap, with a line's dots after it */
	uint8_t *line;
	text_line_t lines[TEXT_LINES];
} title_t;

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
	bitmap_fill(VDP2_VRAM_ADDR(0, 0), header_kept.black * 0x01010101UL, BITMAP_BYTES);
	for (uint32_t y = 0; y < header_kept.picture_height; y++) {
		bitmap_copy(VDP2_VRAM_ADDR(0, 0) + (y * BITMAP_PITCH), room + (y * SCREEN_WIDTH), SCREEN_WIDTH);
	}

	/* The words and the pentagrams, and after them the logo's two places. */
	block = &blocks_kept[BLOCK_DOTS];

	const uint32_t dots_size = (block->size + 7) & ~7U;

	title->frame_size = blocks_kept[BLOCK_LOGO].size;
	vdp1_vram_partitions_set(BITMAP_COMMANDS, dots_size + (2 * title->frame_size), 0, 0);

	vdp1_vram_partitions_t vram;

	vdp1_vram_partitions_get(&vram);
	title->dots = (uint32_t)vram.texture_base;
	title->places[0] = title->dots + dots_size;
	title->places[1] = title->places[0] + title->frame_size;
	if (bcl_lz4_decompress(file + block->place, room, block->packed, block->size) != (int32_t)block->size) {
		return false;
	}
	bitmap_copy(title->dots, room, block->size);

	block = &blocks_kept[BLOCK_FONT];
	title->font = malloc(((block->size + 3) & ~3U) + (TEXT_WIDTH * header_kept.font_height));
	if ((title->font == NULL) ||
	    (bcl_lz4_decompress(file + block->place, (uint8_t *)title->font, block->packed, block->size) != (int32_t)block->size)) {
		return false;
	}
	title->line = (uint8_t *)title->font + ((block->size + 3) & ~3U);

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

	scu_dma_transfer(level, (void *)title->places[place], title->logo + (frame * title->frame_size), title->frame_size);
	scu_dma_transfer_wait(level);
}

static void
_named_put(const title_t *title, vdp1_cmdt_t *command, uint32_t n, int32_t x, int32_t y)
{
	const sprite_t * const sprite = &title->sprites[n];

	bitmap_sprite_put(command, title->dots + sprite->place, sprite->width, sprite->height, x, y);
}

/* A line of words in the middle of the screen, about y. */
static void
_line_put(const title_t *title, vdp1_cmdt_t *command, uint32_t n, int32_t y)
{
	_named_put(title, command, n, (SCREEN_WIDTH - title->sprites[n].width) / 2, y - (title->sprites[n].height / 2));
}

static void
_list_show(const title_t *title, uint32_t first, uint32_t last, uint32_t choice, uint32_t place, uint32_t spin)
{
	const header_t * const header = title->header;
	vdp1_cmdt_t * const list = bitmap_list_start();
	uint32_t count = BITMAP_LIST_FIRST;

	bitmap_sprite_put(&list[count++], title->places[place], header->logo_left, header->logo_height, header->logo_x, header->logo_y);
	bitmap_sprite_put(&list[count++], title->places[place] + ((uint32_t)header->logo_left * header->logo_height), header->logo_right,
	    header->logo_height, header->logo_x + header->logo_left, header->logo_y);

	/* The menu's place is three lines high: fewer go in its middle. */
	int32_t y = header->menu_y + (((2 - (int32_t)(last - first)) * header->menu_pitch) / 2);

	for (uint32_t line = first; line <= last; line++, y += header->menu_pitch) {
		_line_put(title, &list[count++], line + (title->spanish ? SPRITE_SPANISH : 0), y);
		if (line == choice) {
			_named_put(title, &list[count++], SPRITE_FOCUS + spin, header->focus_left[title->spanish], y - (FOCUS_HEIGHT / 2));
			_named_put(title, &list[count++], SPRITE_FOCUS + spin, header->focus_right[title->spanish], y - (FOCUS_HEIGHT / 2));
		}
	}
	_line_put(title, &list[count++], SPRITE_SHARE, header->share_y);
	bitmap_list_send(count);
}

static uint32_t
_held(void)
{
	smpc_peripheral_digital_t pad;

	smpc_peripheral_process();
	smpc_peripheral_digital_port(1, &pad);
	return pad.connected ? pad.pressed.raw : 0;
}

/* The next letter's number, of UTF-8 up to U+00FF. */
static uint32_t
_glyph_next(const char **text)
{
	const uint8_t * const at = (const uint8_t *)*text;

	if ((at[0] & 0xFC) == 0xC0) {
		*text += 2;
		return GLYPHS_ASCII + (((at[0] & 3U) << 6) | (at[1] & 0x3FU)) - 0xA0;
	}
	*text += 1;
	return at[0] - GLYPH_FIRST;
}

static uint32_t
_text_width(const font_t *font, const char *text)
{
	uint32_t width = 0;

	while (*text != '\0') {
		const uint32_t n = _glyph_next(&text);

		width += font->columns[n + 1] - font->columns[n] + TEXT_SPACING;
	}
	return width;
}

static uint32_t
_text_draw(const title_t *title, uint32_t x, const char *text, const uint8_t *table)
{
	const font_t * const font = title->font;
	const uint32_t height = title->header->font_height;

	while (*text != '\0') {
		const uint32_t n = _glyph_next(&text);
		const uint32_t width = font->columns[n + 1] - font->columns[n];
		const uint8_t *from = &font->dots[font->columns[n] * height];

		if ((x + width) > TEXT_WIDTH) {
			break;
		}
		for (uint32_t row = 0; row < height; row++) {
			for (uint32_t i = 0; i < width; i++, from++) {
				if (*from != 0) {
					title->line[(row * TEXT_WIDTH) + x + i] = table[*from];
				}
			}
		}
		x += width + TEXT_SPACING;
	}
	return x;
}

static uint32_t
_text_place(const title_t *title, uint32_t n)
{
	return title->places[0] + (n * TEXT_WIDTH * title->header->font_height);
}

/* The label at the left and the value at the right, with the arrows that change it on the chosen one; a line with no value in the middle. */
static void
_text_line(title_t *title, uint32_t n, const text_line_t *line)
{
	const font_t * const font = title->font;
	const uint8_t * const table = line->gold ? font->gold : font->white;
	const uint32_t size = TEXT_WIDTH * title->header->font_height;
	text_line_t * const now = &title->lines[n];

	/* The texts are constants, in each language: another one is at another place. */
	if ((now->label == line->label) && (now->value == line->value) && (now->gold == line->gold) && (now->width == line->width)) {
		return;
	}
	*now = *line;
	memset(title->line, 0, size);
	if (line->value == NULL) {
		(void)_text_draw(title, (line->width - _text_width(font, line->label)) / 2, line->label, table);
	} else {
		const char * const before = line->gold ? "< " : "", * const after = line->gold ? " >" : "";
		uint32_t x = line->width - _text_width(font, before) - _text_width(font, line->value) - _text_width(font, after);

		(void)_text_draw(title, 0, line->label, table);
		x = _text_draw(title, x, before, table);
		x = _text_draw(title, x, line->value, table);
		(void)_text_draw(title, x, after, table);
	}
	bitmap_copy(_text_place(title, n), title->line, size);
}

static void
_options_show(title_t *title, const options_page_t *page, uint32_t spin)
{
	const int32_t height = title->header->font_height;
	int32_t y = (SCREEN_HEIGHT - TEXT_HEADING - ((int32_t)(page->count - 1) * TEXT_PITCH)) / 2;
	const int32_t middle = (SCREEN_WIDTH - TEXT_WIDTH) / 2, left = page->pad ? PAD_LINES_LEFT : middle;
	const uint32_t width = page->pad ? PAD_LINES_WIDTH : TEXT_WIDTH;

	_text_line(title, 0, &(text_line_t){ .label = page->heading, .gold = true, .width = TEXT_WIDTH });
	for (uint32_t i = 0; i < page->count; i++) {
		_text_line(title, i + 1, &(text_line_t){ .label = page->rows[i].label, .value = page->rows[i].value, .gold = (i == page->chosen),
		    .width = width });
	}

	vdp1_cmdt_t * const list = bitmap_list_start();
	uint32_t count = BITMAP_LIST_FIRST;

	if (page->pad) {
		const int32_t top = y + TEXT_HEADING + ((((PADART_KEYS - 1) * TEXT_PITCH) - PADART_HEIGHT) / 2);

		_named_put(title, &list[count++], SPRITE_PAD, PAD_LEFT, top);
		if (page->chosen < PADART_KEYS) {
			_named_put(title, &list[count++], SPRITE_PAD + 1 + page->chosen, PAD_LEFT + PADART_LIT[page->chosen].x,
			    top + PADART_LIT[page->chosen].y);
		}
	}
	for (uint32_t i = 0; i <= page->count; i++) {
		bitmap_sprite_put(&list[count++], _text_place(title, i), TEXT_WIDTH, height, (i == 0) ? middle : left, y - (height / 2));
		/* Beside the pad there is no room for the pentagrams: what is lit there says which one it is. */
		if ((i == (page->chosen + 1)) && !page->pad) {
			const uint32_t focus = title->sprites[SPRITE_FOCUS].width;

			_named_put(title, &list[count++], SPRITE_FOCUS + spin, left - TEXT_FOCUS_GAP - focus, y - (FOCUS_HEIGHT / 2));
			_named_put(title, &list[count++], SPRITE_FOCUS + spin, left + TEXT_WIDTH + TEXT_FOCUS_GAP, y - (FOCUS_HEIGHT / 2));
		}
		y += (i == 0) ? TEXT_HEADING : TEXT_PITCH;
	}
	bitmap_list_send(count);
}

/* The options' screen, until it is closed. The logo's places are free from the first list on, which has nothing in it. */
static void
_options_run(title_t *title, const title_hooks_t *hooks, uint32_t *before)
{
	const vdp2_scrn_coff_rgb_t dim = { .r = DIM, .g = DIM, .b = DIM };
	uint32_t fields = 0, spin = 0;

	hooks->open();
	(void)bitmap_list_start();
	bitmap_list_send(BITMAP_LIST_FIRST);
	bitmap_fields_wait(2);
	vdp2_scrn_coff_rgb_set(VDP2_SCRN_COFF_B, &dim);
	vdp2_scrn_coff_set(VDP2_SCRN_NBG0, VDP2_SCRN_COFF_B);
	memset(title->lines, 0, sizeof(title->lines));
	_options_show(title, hooks->page(), spin);

	while (true) {
		bitmap_fields_wait(1);
		hooks->tick();
		fields++;

		const uint32_t held = _held();
		const uint32_t pressed = held & ~*before;

		*before = held;
		if ((pressed != 0) && !hooks->press(pressed)) {
			break;
		}

		const bool turn = (fields % LOGO_FIELDS) == 0;

		if (turn) {
			spin = (spin + 1) % FOCUS_FRAMES;
		}
		if (turn || (pressed != 0)) {
			_options_show(title, hooks->page(), spin);
		}
	}
	(void)bitmap_list_start();
	bitmap_list_send(BITMAP_LIST_FIRST);
	bitmap_fields_wait(2);
	vdp2_scrn_coff_set(VDP2_SCRN_NBG0, VDP2_SCRN_COFF_A);
}

/* Undoes what game/view.c doesn't set again: the screens, the sprites' colours' place, the colour offset and the VDP2's memory,
 * which it takes as clear where it hasn't written yet. */
static void
_video_leave(const fade_t *fade)
{
	vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
	bitmap_sprites_leave();
	if (fade != NULL) {
		fade_stop(fade);
		vdp2_scrn_coff_rgb_set(VDP2_SCRN_COFF_A, &FADE_RGB_NONE);
	}
	bitmap_leave();
}

bool
title_run(bool kept, uint8_t *room, uint32_t size, const title_hooks_t *hooks)
{
	static title_t title;
	fade_t fade;

	memset(&title, 0, sizeof(title));
	bitmap_start();

	if (!_load(&title, room, size)) {
		printf("title: no TITLE.BIN, or no room for it\n");
		free(title.font);
		_video_leave(NULL);
		return kept;
	}

	if (!bitmap_set()) {
		free(title.font);
		_video_leave(NULL);
		return kept;
	}
	bitmap_sprites_set();

	if (hooks != NULL) {
		title.spanish = hooks->spanish();
		hooks->loaded();
	}

	const uint32_t first = kept ? SPRITE_CONTINUE : SPRITE_NEW_GAME, last = (hooks != NULL) ? SPRITE_OPTIONS : SPRITE_NEW_GAME;
	uint32_t choice = first, place = 0, frame = 0, spin = 0, fields = 0, leaving = 0;
	/* A button that is down when the title comes up chooses nothing. */
	uint32_t before = 0xFFFF;

	_logo_copy(&title, 0, 0);
	_list_show(&title, first, last, choice, place, spin);
	fade_start(&fade, VDP2_SCRN_NBG0 | VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, &FADE_RGB_BLACK, &FADE_RGB_NONE, FADE_IN_FIELDS);
	bitmap_fields_wait(2);
	vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0);

	while (true) {
		bool changed = false;

		bitmap_fields_wait(1);
		fields++;
		if (hooks != NULL) {
			hooks->tick();
		}

		const bool fading = fade_step(&fade);

		if (leaving != 0) {
			if (!fading) {
				break;
			}
		} else {
			const uint32_t held = _held();
			const uint32_t pressed = held & ~before;

			before = held;
			if (((pressed & PERIPHERAL_DIGITAL_UP) != 0) && (choice != first)) {
				choice--;
				changed = true;
			}
			if (((pressed & PERIPHERAL_DIGITAL_DOWN) != 0) && (choice != last)) {
				choice++;
				changed = true;
			}
			if (((pressed & BUTTONS_CHOOSE) != 0) && (choice == SPRITE_OPTIONS)) {
				/* The picture has to be whole: its offset is the options' from here on. */
				while (fade_step(&fade)) {
					bitmap_fields_wait(1);
				}
				_options_run(&title, hooks, &before);
				title.spanish = hooks->spanish();
				_logo_copy(&title, frame, place);
				changed = true;
			} else if ((pressed & BUTTONS_CHOOSE) != 0) {
				leaving = 1;

				const vdp2_scrn_coff_rgb_t now = fade_offset_get(&fade, fade.step);

				fade_start(&fade, VDP2_SCRN_NBG0 | VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, &now, &FADE_RGB_BLACK,
				    FADE_OUT_FIELDS);
			}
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
			_list_show(&title, first, last, choice, place, spin);
		}
	}

	_video_leave(&fade);
	free(title.font);
	return choice == SPRITE_CONTINUE;
}
