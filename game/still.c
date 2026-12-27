/**
 *    Name:         still.c
 *    Description:  still.h's work. The picture comes in bands, each unpacked by itself to the heap and copied to bitmap.h's bit map.
 *                  The splash's times are the other ports' (s3k-saturn's src/splash.c). A notice's fire is the menus' small logo, its
 *                  frames kept packed: each is unpacked in its turn and copied to the one of two places in the VDP1's memory that
 *                  no list is drawing from.
 *    Version:      0.1.0
 *    Created:      27-12-2026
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
#include "still.h"

#define UNCACHED		0x20000000UL
#define FADE_FIELDS		20	/* a third of a second */
#define WHOLE_FIELDS		120	/* two seconds, at least */
#define COLOURS			256
#define FIRE_NAME		"FIRE.BIN"
#define FIRE_COLOURS		256	/* their place in colour RAM: bitmap.h's sprites' */
#define FIRE_FIELDS		4	/* the original's logo moves every 60 ms, as in title.c */

/* A file's start, as tools/packstill.py writes it. */
typedef struct header {
	char magic[4];
	uint16_t left, top, width, height;
	uint16_t band_rows, bands;
	uint16_t colours[COLOURS];
} header_t;

typedef struct band {
	uint32_t place, packed, size;
} band_t;

static bool _on;
static volatile uint32_t _fields;
static struct {
	const header_t *header;		/* NULL: there is no fire */
	uint8_t *dots;			/* a frame unpacked */
	bool heap;
	uint32_t places[2];
	uint32_t frame, place, turned;
} _fire;

static void
_field(void *work __unused)
{
	_fields++;
}

static bool
_bands_put(const uint8_t *file)
{
	const header_t * const header = (const header_t *)file;
	const band_t * const bands = (const band_t *)(header + 1);
	const uint32_t most = (uint32_t)header->width * header->band_rows;
	uint8_t * const dots = malloc(most);
	uint32_t to = VDP2_VRAM_ADDR(0, 0) + (header->top * BITMAP_PITCH) + header->left;
	bool whole = true;

	for (uint32_t i = 0; whole && (i < header->bands); i++) {
		const band_t * const band = &bands[i];

		whole = (band->size <= most) &&
		    (bcl_lz4_decompress(file + band->place, dots, band->packed, band->size) == (int32_t)band->size);
		for (uint32_t at = 0; whole && (at < band->size); at += header->width, to += BITMAP_PITCH) {
			bitmap_copy(to, dots + at, header->width);
		}
	}
	free(dots);
	return whole;
}

/* The fire's next frame into the place that isn't being drawn from, and then that one's list. */
static bool
_fire_turn(void)
{
	const header_t * const header = _fire.header;
	const band_t * const band = &((const band_t *)(header + 1))[_fire.frame];

	if (bcl_lz4_decompress((const uint8_t *)header + band->place, _fire.dots, band->packed, band->size) != (int32_t)band->size) {
		return false;
	}
	_fire.frame = (_fire.frame + 1) % header->bands;
	_fire.place ^= 1;
	bitmap_copy(_fire.places[_fire.place], _fire.dots, band->size);

	vdp1_cmdt_t * const list = bitmap_list_start();

	bitmap_sprite_put(&list[BITMAP_LIST_FIRST], _fire.places[_fire.place], header->width, header->height, header->left, header->top);
	bitmap_list_send(BITMAP_LIST_FIRST + 1);
	return true;
}

/* Reads the fire to `room`, or to the heap when that is NULL, and leaves its first frame drawn. */
static void
_fire_start(uint8_t *room)
{
	cdfs_path_entry_t entry;

	memset(&_fire, 0, sizeof(_fire));
	if (cdfs_path_find(FIRE_NAME, &entry) != 0) {
		return;
	}
	_fire.heap = (room == NULL);

	uint8_t * const file = _fire.heap ? malloc((entry.size + 2047) & ~2047U) : room;
	const header_t * const header = (const header_t *)file;
	const bool good = cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)file | UNCACHED), entry.size) == 0;

	cpu_cache_purge();
	if (!good || (memcmp(header->magic, "FIR1", 4) != 0)) {
		if (_fire.heap) {
			free(file);
		}
		return;
	}

	const uint32_t size = (((uint32_t)header->width * header->height) + 7) & ~7U;
	volatile uint16_t * const cram = (volatile uint16_t *)VDP2_CRAM_ADDR(FIRE_COLOURS);
	vdp1_vram_partitions_t vram;

	for (uint32_t i = 0; i < COLOURS; i++) {
		cram[i] = header->colours[i];
	}
	vdp1_vram_partitions_set(BITMAP_COMMANDS, 2 * size, 0, 0);
	vdp1_vram_partitions_get(&vram);
	_fire.places[0] = (uint32_t)vram.texture_base;
	_fire.places[1] = _fire.places[0] + size;
	_fire.dots = malloc(size);
	_fire.header = header;
	bitmap_sprites_set();
	(void)_fire_turn();
}

static void
_fire_end(void)
{
	if (_fire.header == NULL) {
		return;
	}
	bitmap_sprites_leave();
	free(_fire.dots);
	if (_fire.heap) {
		free((void *)(uintptr_t)_fire.header);
	}
	_fire.header = NULL;
}

static void
_fade(const vdp2_scrn_coff_rgb_t *from, const vdp2_scrn_coff_rgb_t *to, bool shown)
{
	fade_t fade;

	fade_start(&fade, VDP2_SCRN_NBG0 | VDP2_SCRN_SPRITE, VDP2_SCRN_COFF_A, from, to, FADE_FIELDS);
	bitmap_fields_wait(1);
	if (!shown) {
		vdp2_scrn_display_set(VDP2_SCRN_DISPTP_NBG0);
	}
	while (fade_step(&fade)) {
		bitmap_fields_wait(1);
	}
	if (shown) {
		vdp2_scrn_display_set(VDP2_SCRN_DISP_NONE);
		bitmap_fields_wait(1);
		fade_stop(&fade);
		vdp2_scrn_coff_rgb_set(VDP2_SCRN_COFF_A, &FADE_RGB_NONE);
	}
}

void
still_step(void)
{
	bitmap_fields_wait(1);
	if ((_fire.header != NULL) && ((_fields - _fire.turned) >= FIRE_FIELDS)) {
		_fire.turned = _fields;
		(void)_fire_turn();
	}
}

bool
still_show(const char *name, bool fire, uint8_t *room)
{
	cdfs_path_entry_t entry;

	if (cdfs_path_find(name, &entry) != 0) {
		printf("no %s\n", name);
		return false;
	}

	uint8_t * const file = malloc((entry.size + 2047) & ~2047U);
	const header_t * const header = (const header_t *)file;
	bool good = cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)file | UNCACHED), entry.size) == 0;

	cpu_cache_purge();
	good = good && (memcmp(header->magic, "STL1", 4) == 0);
	if (good) {
		volatile uint16_t * const cram = (volatile uint16_t *)VDP2_CRAM_ADDR(0);

		/* What the BIOS or nobody left in the VDP1's frame buffer isn't to be seen. */
		for (uint32_t i = 0; i < 8; i++) {
			vdp2_sprite_priority_set((vdp2_sprite_register_t)i, 0);
		}
		bitmap_start();
		/* Dot 0 is seen through: the back screen's black. */
		bitmap_fill(VDP2_VRAM_ADDR(0, 0), 0, BITMAP_BYTES);
		for (uint32_t i = 0; i < COLOURS; i++) {
			cram[i] = header->colours[i];
		}
		good = _bands_put(file) && bitmap_set();
		if (!good) {
			bitmap_leave();
		}
	}
	free(file);
	if (!good) {
		printf("%s can't be shown\n", name);
		return false;
	}
	if (fire) {
		_fire_start(room);
	}
	_fade(&FADE_RGB_BLACK, &FADE_RGB_NONE, false);
	_fields = 0;
	vdp_sync_vblank_in_after_set(_field, NULL);
	_on = true;
	return true;
}

void
still_leave(void)
{
	if (!_on) {
		return;
	}
	while (_fields < WHOLE_FIELDS) {
		still_step();
	}
	vdp_sync_vblank_in_after_clear();
	_fade(&FADE_RGB_NONE, &FADE_RGB_BLACK, true);
	_fire_end();
	bitmap_leave();
	_on = false;
}
