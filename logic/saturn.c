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
#include "platform.h"
#ifdef LOGIC_PLAY
#include "../game/title.h"
#endif

#ifdef LOGIC_PLAY
#define DATA_NAME		"LOGIC2.BIN"
#else
#define DATA_NAME		"LOGIC.BIN"
#endif

/* A block's size, before it: 8 bytes, so that what follows keeps the allocator's alignment. */
#define HEAD_SIZE		8

#ifdef LOGIC_PLAY
#define PLAY_LOG_SIZE		0x2000
extern char play_log[PLAY_LOG_SIZE];
extern volatile uint32_t play_log_count, play_tick;
#endif

static const uint8_t *_data;
static uint32_t _data_size;
#ifdef DIABLO_UI
static const uint8_t *_ui;
#endif
static cpu_perf_t _time;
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

#ifdef LOGIC_PLAY
/* Its place is the last of the levels' pictures': none is there yet. */
bool
platform_title(bool kept)
{
	return (_pads != NULL) ? false : title_run(kept, platform_room_end() - TITLE_ROOM, TITLE_ROOM);
}
#endif

/* The BIOS's library takes 24 KB, only while it is used. A game that plays itself keeps nothing and begins from nothing. */
#define SAVE_NAME		"DIABLO"

const char *
platform_save_write(const void *data, uint32_t size)
{
	save_work_t * const work = (_pads == NULL) ? malloc(sizeof(save_work_t)) : NULL;

	if (work == NULL) {
		return "nowhere";
	}
	save_init(work);

	const save_status_t status = save_write(SAVE_DEVICE_INTERNAL, SAVE_NAME, "HERO", BUP_LANG_ENGLISH, data, size, true);

	save_end();
	free(work);
	return save_status_string(status);
}

bool
platform_save_read(void *data, uint32_t size)
{
	save_work_t * const work = (_pads == NULL) ? malloc(sizeof(save_work_t)) : NULL;
	size_t bytes = 0;

	if (work == NULL) {
		return false;
	}
	save_init(work);

	const save_status_t status = save_read(SAVE_DEVICE_INTERNAL, SAVE_NAME, data, size, &bytes);

	save_end();
	free(work);
	return (status == SAVE_OK) && (bytes == size);
}

uint32_t
platform_pad(uint32_t tick)
{
	static const struct { uint16_t from, to; } buttons[] = {
		{ PERIPHERAL_DIGITAL_UP, PLATFORM_PAD_UP }, { PERIPHERAL_DIGITAL_DOWN, PLATFORM_PAD_DOWN },
		{ PERIPHERAL_DIGITAL_LEFT, PLATFORM_PAD_LEFT }, { PERIPHERAL_DIGITAL_RIGHT, PLATFORM_PAD_RIGHT },
		{ PERIPHERAL_DIGITAL_A, PLATFORM_PAD_A }, { PERIPHERAL_DIGITAL_B, PLATFORM_PAD_B }, { PERIPHERAL_DIGITAL_C, PLATFORM_PAD_C },
		{ PERIPHERAL_DIGITAL_X, PLATFORM_PAD_X }, { PERIPHERAL_DIGITAL_Y, PLATFORM_PAD_Y }, { PERIPHERAL_DIGITAL_Z, PLATFORM_PAD_Z },
		{ PERIPHERAL_DIGITAL_L, PLATFORM_PAD_L }, { PERIPHERAL_DIGITAL_R, PLATFORM_PAD_R }, { PERIPHERAL_DIGITAL_START, PLATFORM_PAD_START }
	};
	smpc_peripheral_digital_t pad;
	uint32_t held = 0;

#ifdef LOGIC_PLAY
	play_tick = tick;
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
	for (uint32_t i = 0; i < (sizeof(buttons) / sizeof(*buttons)); i++) {
		held |= ((pad.pressed.raw & buttons[i].from) != 0) ? buttons[i].to : 0;
	}
	return held;
}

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
	vprintf(format, all);
	va_end(all);
#ifdef LOGIC_PLAY
	va_start(all, format);
	_log(format, all);
	va_end(all);
#endif
}

void
platform_stop(void)
{
	printf("END\n");
	while (true) {
	}
}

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

	sci_fast();
	cpu_perf_init();
#ifdef LOGIC_PLAY
	/* The pad, and the clock that the seed and the saved game's date come from. The game that plays itself reads neither
	 * and has it too, so that its times are the played one's. */
	smpc_peripheral_init();
#endif
	dram_cart_init();
	_data = (const uint8_t *)((uintptr_t)dram_cart_area_get() & 0x1FFFFFFF);
	if ((dram_cart_id_get() != DRAM_CART_ID_4MIB) || (cdfs_path_find(DATA_NAME, &entry) != 0) ||
	    (cd_block_sectors_read(entry.starting_fad, (void *)((uintptr_t)_data | 0x20000000), entry.size) != 0)) {
		printf("no 4 MB cartridge, or no " DATA_NAME "\n");
		platform_stop();
	}
	_data_size = entry.size;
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
