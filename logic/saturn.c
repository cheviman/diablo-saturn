/**
 *    Name:         saturn.c
 *    Description:  platform.h on the Saturn: the figures go out of the serial port, the files are in the cartridge and the heap
 *                  is low work RAM's.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <janus.h>
#include <dram-cart.h>
#include <janus/mm/lwram.h>
#include <janus/save.h>

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/sci.h"
#include "choices.h"
#include "language.h"
#include "platform.h"
#ifdef LOGIC_PLAY
#include "../game/bitmap.h"
#include "../game/sound.h"
#include "../game/still.h"
#include "../game/title.h"
#include "../game/view.h"
#endif

#ifdef LOGIC_PLAY
#define DATA_NAME		"LOGIC2.BIN"
#else
#define DATA_NAME		"LOGIC.BIN"
#endif

/* A block's size, before it: 8 bytes, so that what follows keeps the allocator's alignment. */
#define HEAD_SIZE		8

#if defined(LOGIC_PLAY) && !defined(LOGIC_QUIET)
#define PLAY_LOG_SIZE		0x2000
extern char play_log[PLAY_LOG_SIZE];
extern volatile uint32_t play_log_count, play_tick;
#endif

static const uint8_t *_data;
static uint32_t _data_size;
#ifdef DIABLO_UI
static const uint8_t *_ui;
#endif
#ifndef LOGIC_QUIET
static cpu_perf_t _time;
#endif
static uint32_t _heap;
static const uint8_t *_tables;
static const uint32_t *_pads;	/* PADS.BIN: the seed, how many, and by each a tick and the buttons from it on */
static uint32_t _pads_at;

#ifdef LOGIC_PLAY
/* 0.7 KB of high work RAM instead of 11: one plays, and a multitap reads as nothing connected. */
SMPC_PERIPHERAL_NO_MULTITAP();
#endif

/* The levels left behind, at the cartridge's end. */
#define STORE_SIZE		0x18000	/* the shareware's three take 43 KB */
#define CART_SIZE		0x400000
#define TITLE_ROOM		0x200000
#define TITLE_MUSIC		7		/* DevilutionX's TMUSIC_INTRO */
#define CLOCK_FIELDS		60		/* the wait for the first INTBACK, at the most */

extern void *__real_malloc(size_t size);

void *
__wrap_malloc(size_t size)
{
	uint8_t * const block = lwram_malloc(size + HEAD_SIZE);

	if (block == NULL) {
		printf("no memory: %lu bytes, %lu given\n", (unsigned long)size, (unsigned long)_heap);
		abort();
	}
	*(uint32_t *)(uintptr_t)block = size;
	_heap += size;
	return block + HEAD_SIZE;
}

void
__wrap_free(void *pointer)
{
	if (pointer != NULL) {
		uint8_t * const block = (uint8_t *)pointer - HEAD_SIZE;

		_heap -= *(uint32_t *)(uintptr_t)block;
		lwram_free(block);
	}
}

void *
__wrap_calloc(size_t count, size_t size)
{
	void * const pointer = __wrap_malloc(count * size);

	return memset(pointer, 0, count * size);
}

void *
__wrap_realloc(void *pointer, size_t size)
{
	void * const to = __wrap_malloc(size);

	if (pointer != NULL) {
		const uint32_t had = *(uint32_t *)((uintptr_t)pointer - HEAD_SIZE);

		memcpy(to, pointer, (had < size) ? had : size);
		__wrap_free(pointer);
	}
	return to;
}

const uint8_t *
platform_data(void)
{
	return _data;
}

/* The town's maps out of the data file again, where nothing is while a town is made: under the loading's picture, over everything that
 * a town's art takes until then. */
static uint32_t _data_fad;
static bool _away_in;

const uint8_t *
platform_data_away(uint32_t offset, uint32_t size)
{
	uint8_t * const to = platform_room_end() - PLATFORM_SCRATCH - PLATFORM_CUT_ROOM - PLATFORM_AWAY_ROOM;
	const uint32_t first = offset & ~2047U, bytes = offset + size - first;

	if (bytes > PLATFORM_AWAY_ROOM) {
		printf("away: %lu bytes\n", (unsigned long)bytes);
		platform_stop();
	}
	if (!_away_in) {
		if (cd_block_sectors_read(_data_fad + (first / 2048), (void *)((uintptr_t)to | 0x20000000), bytes) != 0) {
			printf("away: not read\n");
			platform_stop();
		}
		cpu_cache_purge();
		_away_in = true;
	}
	return to + (offset - first);
}

void
platform_data_away_drop(void)
{
	_away_in = false;
}

uint8_t *
platform_room(void)
{
	return (uint8_t *)(uintptr_t)_data + ((_data_size + 2047) & ~2047U);
}

uint8_t *
platform_room_end(void)
{
	return (uint8_t *)(uintptr_t)_data + CART_SIZE - STORE_SIZE;
}

uint8_t *
platform_scratch(uint32_t size)
{
	if (size > PLATFORM_SCRATCH) {
		printf("scratch: %lu bytes\n", (unsigned long)size);
		platform_stop();
	}
	return platform_room_end() - PLATFORM_SCRATCH;
}

uint8_t *
platform_store(uint32_t *size)
{
	*size = STORE_SIZE;
	return platform_room_end();
}

const uint8_t *
platform_tables(void)
{
	return _tables;
}

#ifdef DIABLO_UI
const uint8_t *
platform_ui(void)
{
	return _ui;
}
#endif

void
platform_tables_done(void)
{
	_tables = NULL;
}

/* The largest block there is, to the nearest 4 KB: the allocator doesn't say what it has left. */
uint32_t
platform_heap_left(void)
{
	uint32_t size = 0;

	for (uint32_t step = 0x80000; step >= 0x1000; step >>= 1) {
		void * const block = lwram_malloc(size + step);

		if (block != NULL) {
			size += step;
			lwram_free(block);
		}
	}
	return size;
}

uint32_t
platform_seed(void)
{
	smpc_time_t now;
	uint32_t seed;

	if (_pads != NULL) {
		return _pads[0];
	}
	now = *smpc_rtc_time_get();
	memcpy(&seed, (const uint8_t *)&now + sizeof(now) - sizeof(seed), sizeof(seed));
	return seed;
}

/* The buttons a player may change, in PLATFORM_PAD_BUTTONS' order, and the ones that are always the same. */
static const struct { uint16_t from, to; } _own[PLATFORM_PAD_BUTTONS] = {
	{ PERIPHERAL_DIGITAL_A, PLATFORM_PAD_A }, { PERIPHERAL_DIGITAL_B, PLATFORM_PAD_B }, { PERIPHERAL_DIGITAL_C, PLATFORM_PAD_C },
	{ PERIPHERAL_DIGITAL_X, PLATFORM_PAD_X }, { PERIPHERAL_DIGITAL_Y, PLATFORM_PAD_Y }, { PERIPHERAL_DIGITAL_Z, PLATFORM_PAD_Z },
	{ PERIPHERAL_DIGITAL_L, PLATFORM_PAD_L }, { PERIPHERAL_DIGITAL_R, PLATFORM_PAD_R }
}, _fixed[] = {
	{ PERIPHERAL_DIGITAL_UP, PLATFORM_PAD_UP }, { PERIPHERAL_DIGITAL_DOWN, PLATFORM_PAD_DOWN },
	{ PERIPHERAL_DIGITAL_LEFT, PLATFORM_PAD_LEFT }, { PERIPHERAL_DIGITAL_RIGHT, PLATFORM_PAD_RIGHT },
	{ PERIPHERAL_DIGITAL_START, PLATFORM_PAD_START }
};
#define DIRECTIONS	(PLATFORM_PAD_UP | PLATFORM_PAD_DOWN | PLATFORM_PAD_LEFT | PLATFORM_PAD_RIGHT)

static uint8_t _map[PLATFORM_PAD_BUTTONS] = { 0, 1, 2, 3, 4, 5, 6, 7 };
static bool _plain, _quiet;
static bool _spanish;		/* the notices' */

static uint32_t _buttons(uint32_t raw);

#ifdef LOGIC_PLAY
static void
_title_loaded(void)
{
	sound_music(TITLE_MUSIC);
}

static bool
_options_press(uint32_t raw)
{
	return options_press(_buttons(raw));
}

/* Its place is the last of the levels' pictures': none is there yet. The splash has been up until here, while the disc was read. */
bool
platform_title(bool kept)
{
	static const title_hooks_t hooks = { .loaded = _title_loaded, .tick = sound_tick, .open = options_open, .press = _options_press, .page = options_page,
		.spanish = language_spanish };

	still_leave();
	if (_pads != NULL) {
		return false;
	}

	const bool go_on = title_run(kept, platform_room_end() - TITLE_ROOM, TITLE_ROOM, &hooks);

	sound_music(-1);
	return go_on;
}

/* The console's own setting comes with the first INTBACK. */
bool
platform_spanish(void)
{
	for (uint32_t i = 0; (i < CLOCK_FIELDS) && (smpc_smem_get() == NULL); i++) {
		bitmap_fields_wait(1);
		smpc_peripheral_process();
	}
	return smpc_smem_language_get() == SMPC_SMEM_LANGUAGE_SPANISH;
}

/* tools/packstill.py makes a picture for each language. */
static bool
_notice_show(const char *name, uint8_t *room)
{
	char file[16];

	(void)snprintf(file, sizeof(file), "%s.%s", name, _spanish ? "ES" : "EN");
	return still_show(file, true, room);
}

/* The notices say A; START does too. */
static bool
_go_on_held(void)
{
	smpc_peripheral_digital_t pad;

	still_step();
	smpc_peripheral_process();
	smpc_peripheral_digital_port(1, &pad);
	return pad.connected && ((pad.pressed.raw & (PERIPHERAL_DIGITAL_A | PERIPHERAL_DIGITAL_START)) != 0);
}

void
platform_notice(const char *name)
{
	still_leave();
	_spanish = language_spanish();
	if (!_notice_show(name, platform_room_end() - TITLE_ROOM)) {
		return;
	}
	/* One that was down before says nothing. */
	while (_go_on_held()) {
	}
	while (!_go_on_held()) {
	}
	still_leave();
}
#endif

/* The BIOS's library takes 24 KB, only while it is used. A game that plays itself keeps nothing and begins from nothing. */

/* A file has its date, and save_write() writes none until the clock has been read: at the start the first INTBACK may not have come yet. */
static void
_clock_wait(void)
{
#ifdef LOGIC_PLAY
	for (uint32_t i = 0; (i < CLOCK_FIELDS) && (smpc_rtc_time_get()->year == 0); i++) {
		bitmap_fields_wait(1);
		smpc_peripheral_process();
	}
#endif
}

static platform_save_t
_save_state(save_status_t status)
{
	switch (status) {
	case SAVE_OK:
		return PLATFORM_SAVE_OK;
	case SAVE_NOT_FOUND:
		return PLATFORM_SAVE_NONE;
	case SAVE_TOO_SMALL:
		return PLATFORM_SAVE_OTHER;
	case SAVE_NO_SPACE:
		return PLATFORM_SAVE_NO_ROOM;
	case SAVE_UNFORMATTED:
		return PLATFORM_SAVE_UNFORMATTED;
	default:
		return PLATFORM_SAVE_FAILED;
	}
}

platform_save_t
platform_save_write(const char *name, const char *comment, const void *data, uint32_t size)
{
	save_work_t * const work = (_pads == NULL) ? malloc(sizeof(save_work_t)) : NULL;

	if (work == NULL) {
		return PLATFORM_SAVE_NOWHERE;
	}
	save_init(work);
	_clock_wait();

	const save_status_t status = save_write(SAVE_DEVICE_INTERNAL, name, comment, BUP_LANG_ENGLISH, data, size, true);

	save_end();
	free(work);
	printf("save: written, %s\n", save_status_string(status));
	return _save_state(status);
}

platform_save_t
platform_save_read(const char *name, void *data, uint32_t size)
{
	save_work_t * const work = (_pads == NULL) ? malloc(sizeof(save_work_t)) : NULL;
	size_t bytes = 0;

	if (work == NULL) {
		return PLATFORM_SAVE_NOWHERE;
	}
	save_init(work);

	const save_status_t status = save_read(SAVE_DEVICE_INTERNAL, name, data, size, &bytes);

	save_end();
	free(work);
	printf("save: read, %s, %lu bytes\n", save_status_string(status), (unsigned long)bytes);
	return ((status == SAVE_OK) && (bytes != size)) ? PLATFORM_SAVE_OTHER : _save_state(status);
}

void
platform_pad_map(const uint8_t map[PLATFORM_PAD_BUTTONS])
{
	memcpy(_map, map, sizeof(_map));
}

void
platform_pad_plain(bool plain)
{
	_plain = plain;
	_quiet = true;
}

uint8_t
platform_helps_off(uint8_t off)
{
	/* A recorded game's pad was pressed with the target looked for. */
	if (_pads != NULL) {
		off &= (uint8_t)~HELP_TARGET;
	}
	printf("helps off %x\n", off);
	return off;
}

/* The pad's own buttons, as platform.h's. */
static uint32_t
_buttons(uint32_t raw)
{
	uint32_t held = 0;

	for (uint32_t i = 0; i < PLATFORM_PAD_BUTTONS; i++) {
		held |= ((raw & _own[i].from) != 0) ? _own[i].to : 0;
	}
	for (uint32_t i = 0; i < (sizeof(_fixed) / sizeof(*_fixed)); i++) {
		held |= ((raw & _fixed[i].from) != 0) ? _fixed[i].to : 0;
	}
	return held;
}

uint32_t
platform_pad(uint32_t tick)
{
	static uint32_t silent;
	smpc_peripheral_digital_t pad;

#if defined(LOGIC_PLAY) && !defined(LOGIC_QUIET)
	play_tick = tick;
#endif
#ifdef PLAY_ACTIONS
	extern uint32_t play_actions_pad(uint32_t tick);	/* tests/play/actions.cpp */

	return play_actions_pad(tick);
#endif
	if (_pads != NULL) {
		while (((_pads_at + 1) < _pads[1]) && (_pads[2 + ((_pads_at + 1) * 2)] <= tick)) {
			_pads_at++;
		}
		if ((_pads_at + 1) == _pads[1]) {
			platform_stop();	/* the last one is the end */
		}
		return (_pads[2 + (_pads_at * 2)] <= tick) ? _pads[3 + (_pads_at * 2)] : 0;
	}
	smpc_peripheral_process();
	smpc_peripheral_digital_port(1, &pad);
	if (!pad.connected) {
		return 0;
	}

	uint32_t held = _buttons(pad.pressed.raw);

	/* The directions mean the same in both, and the hero walks on when the pause ends. */
	if (_quiet) {
		silent = held & ~DIRECTIONS;
		_quiet = false;
	}
	silent &= held;
	held &= ~silent;
	if (_plain) {
		return held;
	}

	uint32_t mapped = held & (DIRECTIONS | PLATFORM_PAD_START);

	for (uint32_t i = 0; i < PLATFORM_PAD_BUTTONS; i++) {
		mapped |= ((held & _own[i].to) != 0) ? _own[_map[i]].to : 0;
	}
	return mapped;
}

#ifndef LOGIC_QUIET
#ifdef LOGIC_PLAY
/* The last of what was said and how much it was in all, and the tick: tools/drive.py reads them out of the memory. */
char play_log[PLAY_LOG_SIZE] __used;
volatile uint32_t play_log_count __used, play_tick __used;

static void
_log(const char *format, va_list all)
{
	char line[160];
	const int size = vsnprintf(line, sizeof(line), format, all);

	for (int i = 0; (i < size) && (i < ((int)sizeof(line) - 1)); i++) {
		play_log[play_log_count % PLAY_LOG_SIZE] = line[i];
		play_log_count++;
	}
}
#endif

void
platform_say(const char *format, ...)
{
	va_list all;

	va_start(all, format);
#if defined(LOGIC_PLAY) && !defined(SOUND_SAY)
	_log(format, all);	/* said.h says why it isn't the serial port */
#else
	vprintf(format, all);
#endif
	va_end(all);
}
#endif

void
platform_stop(void)
{
	printf("END\n");
	while (true) {
	}
}

#ifndef LOGIC_QUIET
void
platform_time_start(void)
{
	cpu_perf_clear(&_time);
	cpu_perf_start(&_time);
}

uint32_t
platform_time_us(void)
{
	cpu_perf_stop(&_time);
	return cpu_perf_us_get(&_time);
}
#endif

uint32_t
platform_heap(void)
{
	return _heap;
}

/* What the logic asks for and never uses: numbers no game's state comes from. */
int
getentropy(void *to, size_t size)
{
	memset(to, 1, size);
	return 0;
}

#ifndef LOGIC_PICTURE	/* the picture's is game/view.c's */
void
user_init(void)
{
	vdp2_scrn_back_color_set(VDP2_VRAM_ADDR(0, 0x1FFFE), RGB1555(1, 0, 0, 8));
	vdp2_tvmd_display_set();
}
#endif

void
main(void)
{
	cdfs_path_entry_t entry;

#if !defined(LOGIC_PLAY) || defined(SOUND_SAY)
	sci_fast();
#endif
	cpu_perf_init();
#ifdef LOGIC_PLAY
	/* The pad, and the clock that the seed and the saved game's date come from. The game that plays itself reads neither
	 * and has it too, so that its times are the played one's. */
	smpc_peripheral_init();
#endif
	dram_cart_init();
	_data = (const uint8_t *)((uintptr_t)dram_cart_area_get() & 0x1FFFFFFF);
#ifdef LOGIC_PLAY
	uint32_t list_size;
	uint8_t * const list = view_idle_memory(&list_size);

	bitmap_list_memory_set(list, list_size);
	if (dram_cart_id_get() != DRAM_CART_ID_4MIB) {
		printf("no 4 MB cartridge\n");
		/* The texts' file isn't read here: only the language chosen, or the console's. */
		_spanish = options_read();
		(void)_notice_show("NOCART", NULL);
		while (true) {
			still_step();
		}
	}
	(void)still_show("SPLASH.BIN", false, NULL);
#endif
	if ((dram_cart_id_get() != DRAM_CART_ID_4MIB) || (cdfs_path_find(DATA_NAME, &entry) != 0) ||
	    (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)_data | 0x20000000), entry.size) != 0)) {
		printf("no 4 MB cartridge, or no " DATA_NAME "\n");
		platform_stop();
	}
	cpu_cache_purge();
	_data_fad = entry.starting_fad;
	_data_size = logic_data_trim((uint8_t *)(uintptr_t)_data, entry.size);
#ifdef DIABLO_UI
	_ui = platform_room();
	if ((cdfs_path_find("UI.BIN", &entry) != 0) ||
	    (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)_ui | 0x20000000), entry.size) != 0)) {
		printf("no UI.BIN\n");
		platform_stop();
	}
	_data_size = (uint32_t)(_ui - _data) + entry.size;
#endif
#ifdef LOGIC_PLAY
	/* Where the first level's pictures go after. */
	if ((cdfs_path_find("TABLES.BIN", &entry) != 0) ||
	    (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)platform_room() | 0x20000000), entry.size) != 0)) {
		printf("no TABLES.BIN\n");
		platform_stop();
	}
	_tables = platform_room();
	/* In low work RAM: a level with many kinds of monsters fills the cartridge. */
	if (cdfs_path_find("SPANISH.BIN", &entry) == 0) {
		uint8_t * const texts = malloc((entry.size + 2047) & ~2047U);

		if ((texts != NULL) && (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)texts | 0x20000000), entry.size) == 0)) {
			cpu_cache_purge();
			language_file(texts);
		}
	}
	if (cdfs_path_find("PADS.BIN", &entry) == 0) {
		uint32_t * const pads = malloc((entry.size + 2047) & ~2047U);

		if (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)pads | 0x20000000), entry.size) == 0) {
			_pads = pads;
		}
	}
#endif
	cpu_cache_purge();
	logic_run();
	platform_stop();
}
