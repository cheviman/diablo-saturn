/**
 *    Name:         art.c
 *    Description:  The game disc's art files: reading, the codes' tables and a frame's dots.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <janus.h>
#include <cd-block.h>
#include <fs/cd/cdfs.h>

#include "art.h"

#define MAGIC			0x44415254	/* DART */
#define SYMBOLS			256
#define UNCACHED		0x20000000UL
#define SECTOR_SIZE		2048

/* The runs' symbols. */
#define RUN_END			0
#define RUN_DOTS		128
#define RUN_FILL		192
#define DOTS_LESS		127
#define FILL_LESS		190

typedef struct head {
	uint32_t magic, size, animations, dots, runs;
} head_t;

typedef struct record {
	char name[8];
	uint32_t place, none;
} record_t;

uint8_t *
art_read(const char *name, uint8_t *to)
{
	cdfs_path_entry_t entry;

	if ((cdfs_path_find(name, &entry) != 0) ||
	    (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)to | UNCACHED), entry.size) != 0)) {
		printf("%s: not read\nEND\n", name);
		abort();
	}
	cpu_cache_purge();
	return to + ((entry.size + SECTOR_SIZE - 1) & ~(uint32_t)(SECTOR_SIZE - 1));
}

/* A canonical code's table: the symbols by length and then by value, the codes counted up from 0. */
static uint32_t *
_table_make(const uint8_t *lengths)
{
	uint32_t * const table = malloc(ART_CODES * sizeof(uint32_t));
	uint32_t at = 0;

	memset(table, 0, ART_CODES * sizeof(uint32_t));
	for (uint32_t length = 1; length <= ART_CODE_BITS; length++) {
		for (uint32_t symbol = 0; symbol < SYMBOLS; symbol++) {
			if (lengths[symbol] != length) {
				continue;
			}
			for (uint32_t n = 1U << (ART_CODE_BITS - length); (n != 0) && (at < ART_CODES); n--) {
				table[at++] = (1U << (length + 16)) | (length << 8) | symbol;
			}
		}
	}
	return table;
}

void
art_open(art_t *art, const uint8_t *file)
{
	const head_t * const head = (const head_t *)file;

	if (head->magic != MAGIC) {
		printf("not an art file\nEND\n");
		abort();
	}
	art->file = file;
	art->dots = _table_make(file + head->dots);
	art->runs = _table_make(file + head->runs);
}

uint32_t
art_keep(uint8_t *file, bool (*wanted)(const char *name))
{
	head_t * const head = (head_t *)file;
	record_t * const records = (record_t *)(head + 1);
	uint32_t last = 0, to = head->size;

	for (uint32_t i = 0; i < head->animations; i++) {
		to = ((records[i].place != 0) && (records[i].place < to)) ? records[i].place : to;
	}
	/* By their places, from the first: the records may be in another order. */
	while (true) {
		record_t *record = NULL;
		uint32_t end = head->size;

		for (uint32_t i = 0; i < head->animations; i++) {
			const uint32_t place = records[i].place;

			if ((place > last) && ((record == NULL) || (place < record->place))) {
				record = &records[i];
			}
		}
		if (record == NULL) {
			break;
		}
		last = record->place;
		for (uint32_t i = 0; i < head->animations; i++) {
			end = ((records[i].place > last) && (records[i].place < end)) ? records[i].place : end;
		}

		char name[sizeof(record->name) + 1] = { 0 };

		memcpy(name, record->name, sizeof(record->name));
		if (!wanted(name)) {
			record->place = 0;
			continue;
		}

		const uint32_t down = last - to;
		uint32_t *word = (uint32_t *)(file + to);

		for (const uint32_t *from = (const uint32_t *)(file + last); from < (const uint32_t *)(file + end); ) {
			*word++ = *from++;
		}

		art_animation_t * const animation = (art_animation_t *)(file + to);

		for (uint32_t i = 0; i < ((uint32_t)animation->count * animation->directions); i++) {
			((art_frame_t *)animation->frames)[i].bits -= down;
		}
		record->place = to;
		to += end - last;
	}
	return to;
}

const art_animation_t *
art_animation_find(const art_t *art, const char *name)
{
	const head_t * const head = (const head_t *)art->file;
	const record_t *record = (const record_t *)(head + 1);

	for (uint32_t i = 0; i < head->animations; i++, record++) {
		if (strncmp(record->name, name, sizeof(record->name)) == 0) {
			return (record->place != 0) ? (const art_animation_t *)(art->file + record->place) : NULL;
		}
	}
	return NULL;
}

/* The window has the next bits from its top down, `have` of them, 16 at least when a code is taken out: a code is 10 at most, so
 * one word more is enough after each. _places[have] is 1 << (16 - have), where that word goes. */
static const uint16_t _places[17] = { 0, 0x8000, 0x4000, 0x2000, 0x1000, 0x800, 0x400, 0x200, 0x100, 0x80, 0x40, 0x20, 0x10, 8, 4, 2, 1 };

#define CODE_TAKE(table, symbol) do {						\
	const uint32_t entry = (table)[window >> (32 - ART_CODE_BITS)];		\
										\
	(symbol) = (uint8_t)entry;						\
	window *= entry >> 16;							\
	have -= (int32_t)((entry >> 8) & 0xF);					\
	if (have < 16) {							\
		window |= (uint32_t)*from++ * _places[have];			\
		have += 16;							\
	}									\
} while (0)

void
art_decode(uint8_t *picture, const art_t *art, const art_frame_t *frame, const uint8_t *table)
{
	const uint16_t *from = (const uint16_t *)(art->file + frame->bits);
	const uint32_t * const dots = art->dots;
	const uint32_t * const runs = art->runs;
	uint32_t window = ((uint32_t)from[0] << 16) | from[1];
	int32_t have = 32;

	from += 2;
	while (true) {
		uint32_t run, colour;

		CODE_TAKE(runs, run);
		if (run < RUN_DOTS) {
			if (run == RUN_END) {
				return;
			}
			picture += run;
		} else if (run < RUN_FILL) {
			for (uint32_t n = run - DOTS_LESS; n != 0; n--) {
				CODE_TAKE(dots, colour);
				*picture++ = table[colour];
			}
		} else {
			CODE_TAKE(dots, colour);
			colour = table[colour];
			for (uint32_t n = run - FILL_LESS; n != 0; n--) {
				*picture++ = (uint8_t)colour;
			}
		}
	}
}
