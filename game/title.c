/**
 *    Name:         title.c
 *    Description:  title.h's work. The picture is bitmap.h's bit map. The logo, the words and the
 *                  pentagrams are VDP1 sprites over it, so that the logo's frames change between fields and never tear: its 15
 *                  frames are unpacked into the cartridge at the start, and each is copied by the SCU's DMA into the one of two
 *                  places in the VDP1's memory that no list is drawing from, in parts, each once the field's drawing has ended.
 *                  In double-density interlace the VDP1 draws its list again every field (vdp1.h, vdp1_sync_draw_wait()). The data is
 *                  tools/packtitle.py's TITLE.BIN.
 *                  The options are lines of text in Janus's text.h, a sprite each letter, over the picture made dark by the VDP2's
 *                  colour offset.
 *    Version:      0.3.0
 *    Created:      26-12-2026
 *    Modified:     29-12-2026 (0.2.0: on Janus's list, sprite memory and text), 01-01-2027 (0.3.0: the logo's copy in parts, and black between the menu and the options)
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <string.h>

#include <janus.h>
#include <bcl.h>
#include <cd-block.h>
#include <draw_list.h>
#include <fade.h>
#include <fs/cd/cdfs.h>
#include <sprite_vram.h>
#include <text.h>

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
#define BLOCK_LOGO		2
#define BLOCK_FONT		(BLOCK_LOGO + LOGO_FRAMES)	/* the last one, for the frames unpack over the others */
#define BLOCKS			(BLOCK_FONT + 1)

/* Fields: the original's logo moves every 60 ms (DiabloUI's UiImageAnimatedClx), 4 fields are 67. */
#define LOGO_FIELDS		4
/* A frame's copy goes in parts, one a field. Writes go before the VDP1's reads (ST-013-R3, glossary, "access"), and a console takes 15.8 to
 * 17.7 cycles for a long word from the cartridge (srg320's captures, saturn-chevoz docs/srg320-captures.md): the whole frame, 119,232 bytes, is
 * 18 ms, longer than a field, and the list that had to be drawn in it wasn't (https://github.com/cheviman/diablo-saturn/issues/15). */
#define LOGO_PARTS		4
/* A part's lines, as vdp1_sync_draw_wait() counts them, in command tables of 32 bytes and 16 a line: 512 bytes, where that copy makes about
 * 410. So it is told of a third more than there is. */
#define LOGO_PART_TABLES(size)	((((size) * 4) / 3) / 32)
#define FADE_IN_FIELDS		32
#define FADE_OUT_FIELDS		20
/* From the menu to the options and back: to black, and from it. */
#define CHANGE_FIELDS		8
/* From a list being sent to its drawing being the one that is seen, both of a frame's fields. */
#define LIST_FIELDS		3

/* The options' lines. */
#define TEXT_WIDTH		440
#define TEXT_PITCH		30
#define TEXT_COLOURS		16	/* a font's, as a table of the VDP1's: 4 bits a dot */
#define TEXT_TABLES		2	/* white and gold */
#define TEXT_HEADING		46	/* from the heading's middle to the first line's */
#define TEXT_SPACING		1	/* dots between two letters */
#define TEXT_FOCUS_GAP		12
#define TEXT_VALUE_MOST		64	/* a value's bytes, with its arrows */
/* A page with the pad: it is at the left, and the lines beside it. */
#define PAD_LEFT		32
#define PAD_LINES_LEFT		324
#define PAD_LINES_WIDTH		280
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

/* The options' letters: this, and then text.h's tables and the glyphs, one after the other (_font_open). In the 8-bit frame buffer a dot
 * is its table's word's low byte, so the tables have colour RAM's numbers and not colours. */
typedef struct font {
	uint16_t glyphs, width, height, size;
	uint32_t chars[];
} font_t;

typedef struct title {
	const header_t *header;
	const sprite_t *sprites;
	const uint8_t *logo;		/* the frames, unpacked in the cartridge */
	uint32_t frame_size;
	uint32_t dots;			/* the VDP1's memory: the words and pentagrams, */
	uint32_t places[2];		/* and the two places a logo frame is copied to */
	bool spanish;
	const font_t *letters;		/* in the cartridge: text.h reads its tables from there, and the SCU's DMA the glyphs */
	text_font_t font;
	text_vdp1_t white, gold;	/* the same glyphs, each with its colours */
} title_t;

/* The letters, unpacked at title->letters, to the VDP1's memory: they are there at the second field. */
static bool
_font_open(title_t *title)
{
	const font_t * const letters = title->letters;
	const uint16_t * const char_glyphs = (const uint16_t *)&letters->chars[letters->glyphs];
	const uint16_t * const white = &char_glyphs[letters->glyphs], * const gold = &white[TEXT_COLOURS];
	const uint8_t * const widths = (const uint8_t *)&gold[TEXT_COLOURS];

	title->font = (text_font_t){ .glyphs = &widths[(letters->glyphs + 3U) & ~3U], .chars = letters->chars, .char_glyphs = char_glyphs,
	    .widths = widths, .glyph_count = letters->glyphs, .glyph_width = (uint8_t)letters->width, .glyph_height = (uint8_t)letters->height,
	    .glyph_size = letters->size };
	if (!text_vdp1_load(&title->white, &title->font, white, TEXT_SPACING)) {
		return false;
	}

	void * const table = sprite_vram_alloc(SPRITE_VRAM_LUT, SPRITE_VRAM_LUT_SIZE, NULL);

	title->gold = title->white;
	title->gold.lut_base = (vdp1_vram_t)(uintptr_t)table;
	return (table != NULL) && sprite_vram_load(table, gold, SPRITE_VRAM_LUT_SIZE);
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
	volatile uint16_t * const cram = (volatile uint16_t *)VDP2_CRAM_ADDR(BITMAP_SPRITE_COLOURS);

	/* The file's start is needed after the frames are over it: what of it stays is copied out. */
	static header_t header_kept;
	static sprite_t sprites_kept[SPRITES];
	static block_t blocks_kept[BLOCKS];

	header_kept = *header;
	memcpy(sprites_kept, sprites, sizeof(sprites_kept));
	memcpy(blocks_kept, blocks, sizeof(blocks_kept));
	title->header = &header_kept;
	title->sprites = sprites_kept;
	for (uint32_t i = 0; i < BITMAP_COLOURS; i++) {
		cram[i] = colours[BITMAP_COLOURS + i];
	}

	const uint32_t bitmap = bitmap_set(colours);

	/* The picture, over black. */
	const block_t *block = &blocks_kept[BLOCK_PICTURE];

	if ((block->size != ((uint32_t)SCREEN_WIDTH * header_kept.picture_height)) ||
	    (bcl_lz4_decompress(file + block->place, room, block->packed, block->size) != (int32_t)block->size)) {
		return false;
	}
	bitmap_fill(bitmap, header_kept.black * 0x01010101UL, BITMAP_PITCH * SCREEN_HEIGHT);
	for (uint32_t y = 0; y < header_kept.picture_height; y++) {
		bitmap_copy(bitmap + (y * BITMAP_PITCH), room + (y * SCREEN_WIDTH), SCREEN_WIDTH);
	}

	/* The words and the pentagrams, the logo's two places and the options' letters. */
	block = &blocks_kept[BLOCK_DOTS];
	title->frame_size = blocks_kept[BLOCK_LOGO].size;
	/* The letters' block has their tables too, which stay out of there: some room is left over. */
	bitmap_sprites_room(TITLE_COMMANDS, BITMAP_BLOCKS(block->size) + (2 * BITMAP_BLOCKS(title->frame_size)) +
	    BITMAP_BLOCKS(blocks_kept[BLOCK_FONT].size), TEXT_TABLES);
	title->dots = (uint32_t)(uintptr_t)sprite_vram_alloc(SPRITE_VRAM_CHAR, block->size, NULL);
	for (uint32_t i = 0; i < 2; i++) {
		title->places[i] = (uint32_t)(uintptr_t)sprite_vram_alloc(SPRITE_VRAM_CHAR, title->frame_size, NULL);
	}
	if (bcl_lz4_decompress(file + block->place, room, block->packed, block->size) != (int32_t)block->size) {
		return false;
	}
	bitmap_copy(title->dots, room, block->size);

	for (uint32_t i = 0; i < LOGO_FRAMES; i++) {
		block = &blocks_kept[BLOCK_LOGO + i];
		if ((block->size != title->frame_size) ||
		    (bcl_lz4_decompress(file + block->place, room + (i * title->frame_size), block->packed, block->size) !=
			(int32_t)block->size)) {
			return false;
		}
	}

	/* The letters go after the frames, in the cartridge: the SCU's DMA doesn't reach low work RAM, which is this program's heap. */
	uint8_t * const letters = room + (((LOGO_FRAMES * title->frame_size) + 3) & ~3U);

	block = &blocks_kept[BLOCK_FONT];
	title->letters = (const font_t *)letters;
	if ((bcl_lz4_decompress(file + block->place, letters, block->packed, block->size) != (int32_t)block->size) || !_font_open(title)) {
		return false;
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

/* The next part, in what is left of the field once the list has been drawn; false, not enough is, and it waits for another one. */
static bool
_logo_part_copy(title_t *title, uint32_t frame, uint32_t place, uint32_t part)
{
	const uint32_t size = ((title->frame_size / LOGO_PARTS) + 3) & ~3U, at = part * size;
	const uint32_t left = title->frame_size - at, bytes = (left < size) ? left : size;

	if (!vdp1_sync_draw_wait((uint16_t)LOGO_PART_TABLES(bytes))) {
		return false;
	}

	const scu_dma_level_t level = scu_dma_level_unused_get();

	scu_dma_transfer(level, (void *)(title->places[place] + at), title->logo + (frame * title->frame_size) + at, bytes);
	scu_dma_transfer_wait(level);
	return true;
}

static void
_named_add(const title_t *title, uint32_t n, int32_t x, int32_t y)
{
	const sprite_t * const sprite = &title->sprites[n];

	bitmap_sprite_add(title->dots + sprite->place, sprite->width, sprite->height, x, y);
}

/* A line of words in the middle of the screen, about y. */
static void
_line_add(const title_t *title, uint32_t n, int32_t y)
{
	_named_add(title, n, (SCREEN_WIDTH - title->sprites[n].width) / 2, y - (title->sprites[n].height / 2));
}

static void
_list_show(const title_t *title, uint32_t first, uint32_t last, uint32_t choice, uint32_t place, uint32_t spin)
{
	const header_t * const header = title->header;

	draw_list_begin(NULL);
	bitmap_sprite_add(title->places[place], header->logo_left, header->logo_height, header->logo_x, header->logo_y);
	bitmap_sprite_add(title->places[place] + ((uint32_t)header->logo_left * header->logo_height), header->logo_right,
	    header->logo_height, header->logo_x + header->logo_left, header->logo_y);

	/* The menu's place is three lines high: fewer go in its middle. */
	int32_t y = header->menu_y + (((2 - (int32_t)(last - first)) * header->menu_pitch) / 2);

	for (uint32_t line = first; line <= last; line++, y += header->menu_pitch) {
		_line_add(title, line + (title->spanish ? SPRITE_SPANISH : 0), y);
		if (line == choice) {
			_named_add(title, SPRITE_FOCUS + spin, header->focus_left[title->spanish], y - (FOCUS_HEIGHT / 2));
			_named_add(title, SPRITE_FOCUS + spin, header->focus_right[title->spanish], y - (FOCUS_HEIGHT / 2));
		}
	}
	_line_add(title, SPRITE_SHARE, header->share_y);
	bitmap_list_send();
}

static uint32_t
_held(void)
{
	smpc_peripheral_digital_t pad;

	smpc_peripheral_process();
	smpc_peripheral_digital_port(1, &pad);
	return pad.connected ? pad.pressed.raw : 0;
}

static void
_text_line_add(const title_t *title, const char *label, const char *value, bool gold, int32_t x, int32_t y, int32_t width)
{
	const text_vdp1_t * const text = gold ? &title->gold : &title->white;

	if (value == NULL) {
		(void)text_vdp1_draw(text, label, (int16_t)(x + ((width - (int32_t)text_width(text->font, text->spacing, label)) / 2)), (int16_t)y, 0);
		return;
	}

	char line[TEXT_VALUE_MOST];

	(void)snprintf(line, sizeof(line), gold ? "< %s >" : "%s", value);
	(void)text_vdp1_draw(text, label, (int16_t)x, (int16_t)y, 0);
	(void)text_vdp1_draw(text, line, (int16_t)(x + width - (int32_t)text_width(text->font, text->spacing, line)), (int16_t)y, 0);
}

static void
_options_show(const title_t *title, const options_page_t *page, uint32_t spin)
{
	const int32_t height = title->header->font_height;
	int32_t y = (SCREEN_HEIGHT - TEXT_HEADING - ((int32_t)(page->count - 1) * TEXT_PITCH)) / 2;
	const int32_t middle = (SCREEN_WIDTH - TEXT_WIDTH) / 2, left = page->pad ? PAD_LINES_LEFT : middle;
	const int32_t width = page->pad ? PAD_LINES_WIDTH : TEXT_WIDTH;

	draw_list_begin(NULL);
	if (page->pad) {
		const int32_t top = y + TEXT_HEADING + ((((PADART_KEYS - 1) * TEXT_PITCH) - PADART_HEIGHT) / 2);

		_named_add(title, SPRITE_PAD, PAD_LEFT, top);
		if (page->chosen < PADART_KEYS) {
			_named_add(title, SPRITE_PAD + 1 + page->chosen, PAD_LEFT + PADART_LIT[page->chosen].x,
			    top + PADART_LIT[page->chosen].y);
		}
	}
	for (uint32_t i = 0; i <= page->count; i++) {
		if (i == 0) {
			_text_line_add(title, page->heading, NULL, true, middle, y - (height / 2), TEXT_WIDTH);
		} else {
			_text_line_add(title, page->rows[i - 1].label, page->rows[i - 1].value, (i - 1) == page->chosen, left, y - (height / 2), width);
		}
		/* Beside the pad there is no room for the pentagrams: what is lit there says which one it is. */
		if ((i == (page->chosen + 1)) && !page->pad) {
			const uint32_t focus = title->sprites[SPRITE_FOCUS].width;

			_named_add(title, SPRITE_FOCUS + spin, left - TEXT_FOCUS_GAP - focus, y - (FOCUS_HEIGHT / 2));
			_named_add(title, SPRITE_FOCUS + spin, left + TEXT_WIDTH + TEXT_FOCUS_GAP, y - (FOCUS_HEIGHT / 2));
		}
		y += (i == 0) ? TEXT_HEADING : TEXT_PITCH;
	}
	bitmap_list_send();
}

/* To black, or from it, the picture and what is over it: the picture is `dark` under the options. What is on the screen is changed while
 * nothing is seen, for a list and the picture's offset don't get there in the same field: one was seen without the other, which was a blink
 * (https://github.com/cheviman/diablo-saturn/issues/15). */
static void
_change_fade(const title_hooks_t *hooks, bool dark, bool out)
{
	static const vdp2_scrn_coff_rgb_t dim = { .r = DIM, .g = DIM, .b = DIM };
	const vdp2_scrn_coff_rgb_t * const lit = dark ? &dim : &FADE_RGB_NONE;
	fade_t picture, sprites;
	bool going = true;

	fade_start(&picture, VDP2_SCRN_NBG0, VDP2_SCRN_COFF_B, out ? lit : &FADE_RGB_BLACK, out ? &FADE_RGB_BLACK : lit, CHANGE_FIELDS);
	fade_start(&sprites, VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, out ? &FADE_RGB_NONE : &FADE_RGB_BLACK,
	    out ? &FADE_RGB_BLACK : &FADE_RGB_NONE, CHANGE_FIELDS);
	while (going) {
		bitmap_fields_wait(1);
		hooks->tick();
		going = fade_step(&picture);
		(void)fade_step(&sprites);
	}
}

/* The options' screen, until it is closed, from the menu's to black. */
static void
_options_run(title_t *title, const title_hooks_t *hooks, uint32_t *before)
{
	uint32_t fields = 0, spin = 0;

	hooks->open();
	_change_fade(hooks, false, true);
	_options_show(title, hooks->page(), spin);
	bitmap_fields_wait(LIST_FIELDS);
	_change_fade(hooks, true, false);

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
	_change_fade(hooks, true, true);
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
		_video_leave(NULL);
		return kept;
	}

	bitmap_sprites_set();

	if (hooks != NULL) {
		title.spanish = hooks->spanish();
		hooks->loaded();
	}

	const uint32_t first = kept ? SPRITE_CONTINUE : SPRITE_NEW_GAME, last = (hooks != NULL) ? SPRITE_OPTIONS : SPRITE_NEW_GAME;
	uint32_t choice = first, place = 0, frame = 0, part = 0, spin = 0, fields = 0, leaving = 0;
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
				_list_show(&title, first, last, choice, place, spin);
				bitmap_fields_wait(LIST_FIELDS);
				_change_fade(hooks, false, false);
			} else if ((pressed & BUTTONS_CHOOSE) != 0) {
				leaving = 1;

				const vdp2_scrn_coff_rgb_t now = fade_offset_get(&fade, fade.step);

				fade_start(&fade, VDP2_SCRN_NBG0 | VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, &now, &FADE_RGB_BLACK,
				    FADE_OUT_FIELDS);
			}
		}

		/* Into the place the list isn't drawing from, which then takes its turn. */
		if ((part < LOGO_PARTS) && _logo_part_copy(&title, (frame + 1) % LOGO_FRAMES, place ^ 1, part)) {
			part++;
		}
		if ((fields >= LOGO_FIELDS) && (part == LOGO_PARTS)) {
			frame = (frame + 1) % LOGO_FRAMES;
			place ^= 1;
			part = 0;
			fields = 0;
			spin = (spin + 1) % FOCUS_FRAMES;
			changed = true;
		}
		if (changed) {
			_list_show(&title, first, last, choice, place, spin);
		}
	}

	_video_leave(&fade);
	return choice == SPRITE_CONTINUE;
}
