/**
 *    Name:         sound.c
 *    Description:  See sound.h.
 *
 *                  All the sound RAM after Janus's driver is taken at the start: SFX.BIN's samples first, and the level's
 *                  monsters' after them. A slot plays a sample from its place there, so a sound costs one command.
 *                  The music is CD audio: the CD block and the SCSP play it with no CPU time and no sound RAM. A stream
 *                  (codec/stream.h) would take 2.5 ms of the master a frame at 22,050 Hz mono by the header's figures, and
 *                  a feed's sound RAM, which the effects need.
 *    Version:      0.2.0
 *    Created:      26-12-2026
 *    Changed:      27-12-2026, the music goes on after a read of the disc
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <janus.h>
#include <cd-block.h>
#include <fs/cd/cdfs.h>
#include <scsp.h>

#include "sound.h"

#define SFX_MAGIC		0x44534658	/* DSFX */
#define MONSTER_MAGIC		0x444D4F4E	/* DMON */
#define UNCACHED		0x20000000UL
#define SECTOR_SIZE		2048
/* Read at a time: a piece of heap under the 8 KB the game's memory allows. */
#define CHUNK_SECTORS		3
#define CHUNK_SIZE		(CHUNK_SECTORS * SECTOR_SIZE)
/* The room is taken in pieces a slot reaches whole (ST-077-R2 p. 37), so that none needs a ring. */
#define PIECES_MOST		8
#define EFFECTS_MOST		112
#define VOICES			12
#define KINDS			4
#define VARIANTS		2
#define SOUNDS			(KINDS * VARIANTS)
#define KEY_NONE		0xFFFF
#define KEY_MONSTER		0x8000
#define SCSP_RATE		44100
/* TL steps are of 0.375 dB (ST-077-R2 p. 72), and DevilutionX's volume has 64 to a dB. */
#define VOLUME_PER_TL		24
#define VOLUME_SILENT		(-6400)
/* 6 dB under full, so that the slots that sound at once don't clip. */
#define HEADROOM_TL		16
#define TL_MOST			255
/* DIPAN's steps are of 3 dB (p. 86), and DevilutionX's pan has 300 to a dB (PanLogToLeftRight). */
#define PAN_PER_STEP		900
#define PAN_STEPS		15
#define PAN_LEFT_BIT		0x10
/* snd_play_snd()'s: the same sound isn't started twice closer than this. */
#define AGAIN_US		80000
/* How often the drive is asked whether the music goes on. */
#define MUSIC_CHECK_US		1000000
#define MUSIC_LEVEL		6		/* EFSDL: 6 dB under full, until sound_music_level() */
#define MUSIC_IDS		8

/* For tests/sound/game.py: what is asked of the SCSP, said by the serial port as it is asked. */
#ifdef SOUND_SAY
#define SAY(...)		printf(__VA_ARGS__)
#else
#define SAY(...)		((void)0)
#endif

typedef struct entry {
	uint16_t id;
	uint16_t fns;
	uint32_t place;		/* in the room */
	uint16_t length;
	int8_t oct;
	uint8_t tl;
} entry_t;

typedef struct voice {
	uint32_t start, end;	/* in microseconds */
	uint32_t tick;
	uint16_t key;
} voice_t;

typedef struct sfx_head {
	uint32_t magic;
	uint16_t count, none;
} sfx_head_t;

/* SFX.BIN's entry: entry_t's fields, the place from the data's start. */
typedef struct sfx_entry {
	uint16_t id, fns;
	uint32_t offset;
	uint16_t length;
	int8_t oct;
	uint8_t tl;
} sfx_entry_t;

typedef struct monster_head {
	uint32_t magic, first, second;
	struct {
		uint32_t offset;
		uint16_t length, fns;
		int8_t oct;
		uint8_t tl;
		uint16_t none;
	} sounds[SOUNDS];
} monster_head_t;

/* The disc's tracks of the shareware's music, by _music_id: the town's, the dungeon's for every level, the intro's. */
static const uint8_t _tracks[MUSIC_IDS] = { 2, 3, 3, 3, 3, 3, 3, 4 };

static entry_t _effects[EFFECTS_MOST];
static uint32_t _effect_count;
static entry_t _monsters[SOUND_FOLDERS][SOUNDS];
static voice_t _voices[VOICES];
static scsp_sound_sample_t _room[PIECES_MOST];
static uint32_t _room_size, _effects_size;
static cpu_perf_t _clock;
static uint32_t _now, _tick, _checked;
static uint8_t _track;		/* the disc's, 0 none */
static cd_block_cdda_place_t _place;	/* where a read of the disc took the pickup from the music */
static bool _held, _going_on;	/* between sound_disc_take() and _give(); the track's repeat still to be given back */
static bool _ready;
static sound_figures_t _figures;

static void
_clock_read(void)
{
	cpu_perf_stop(&_clock);
	_now += cpu_perf_us_get(&_clock);
	cpu_perf_clear(&_clock);
	cpu_perf_start(&_clock);
}

static void
_room_write(uint32_t place, const uint8_t *from, uint32_t size)
{
	while (size != 0) {
		const uint32_t piece = place / SCSP_SOUND_SAMPLES_MAX, at = place % SCSP_SOUND_SAMPLES_MAX;
		const uint32_t part = (size < (_room[piece].length - at)) ? size : (_room[piece].length - at);

		if (scsp_sound_sample_write(&_room[piece], at, from, part) != SCSP_SOUND_OK) {
			_figures.refused++;
		}
		place += part;
		from += part;
		size -= part;
	}
}

/* size bytes of a file from the byte first, into the room at place. */
static bool
_room_read(const cdfs_path_entry_t *file, uint32_t first, uint32_t size, uint32_t place, uint8_t *chunk)
{
	uint32_t sector = first / SECTOR_SIZE, skip = first % SECTOR_SIZE;

	while (size != 0) {
		const uint32_t wanted = skip + size, bytes = (wanted < CHUNK_SIZE) ? wanted : CHUNK_SIZE;

		if (cd_block_sectors_read(file->starting_fad + sector, chunk, bytes) != 0) {
			return false;
		}
		_room_write(place, &chunk[skip], bytes - skip);
		place += bytes - skip;
		size -= bytes - skip;
		sector += CHUNK_SECTORS;
		skip = 0;
	}
	return true;
}

/* A file's first sector, at chunk. */
static bool
_head_read(const char *name, cdfs_path_entry_t *file, uint8_t *chunk, uint32_t magic)
{
	return (cdfs_path_find(name, file) == 0) &&
	    (cd_block_sectors_read(file->starting_fad, chunk, SECTOR_SIZE) == 0) &&
	    (*(const uint32_t *)chunk == magic);
}

static void
_music_start(void)
{
	SAY("M %u\n", _track);
	_going_on = false;
	if (cd_block_cdda_play(_track, _track, CD_BLOCK_CDDA_REPEAT_FOREVER) != 0) {
		_figures.refused++;
	}
	_checked = _now;
}

void
sound_music_level(unsigned level)
{
	(void)scsp_sound_cdda_level_set(SCSP_SOUND_CDDA_LEFT, (uint8_t)level, SCSP_SOUND_CDDA_PAN_LEFT);
	(void)scsp_sound_cdda_level_set(SCSP_SOUND_CDDA_RIGHT, (uint8_t)level, SCSP_SOUND_CDDA_PAN_RIGHT);
}

void
sound_start(void)
{
	uint8_t * const heap = malloc(CHUNK_SIZE);
	/* The CD block's words go past the cache. */
	uint8_t * const chunk = (uint8_t *)((uintptr_t)heap | UNCACHED);
	cdfs_path_entry_t file;

	_ready = false;
	_effect_count = 0;
	_room_size = 0;
	memset(_monsters, 0, sizeof(_monsters));
	for (uint32_t i = 0; i < VOICES; i++) {
		_voices[i].key = KEY_NONE;
		_voices[i].start = _voices[i].end = 0;
	}
	cpu_perf_clear(&_clock);
	cpu_perf_start(&_clock);

	scsp_sound_init();
	for (uint32_t i = 0; i < PIECES_MOST; i++) {
		const uint32_t left = scsp_sound_free_get() & ~3UL;
		const uint32_t size = (left < SCSP_SOUND_SAMPLES_MAX) ? left : SCSP_SOUND_SAMPLES_MAX;

		if ((size == 0) || (scsp_sound_sample_take(&_room[i], size, true) != SCSP_SOUND_OK)) {
			break;
		}
		_room_size += size;
		if (size < SCSP_SOUND_SAMPLES_MAX) {
			break;
		}
	}
	sound_music_level(MUSIC_LEVEL);

	if ((heap == NULL) || !_head_read("SFX.BIN", &file, chunk, SFX_MAGIC)) {
		printf("sound: no SFX.BIN\n");
		free(heap);
		return;
	}

	const uint32_t count = ((const sfx_head_t *)chunk)->count;
	const uint32_t data = sizeof(sfx_head_t) + (count * sizeof(sfx_entry_t));

	if ((count > EFFECTS_MOST) || (((uint32_t)file.size - data) > _room_size)) {
		printf("sound: SFX.BIN doesn't fit\n");
		free(heap);
		return;
	}
	for (uint32_t i = 0; i < count; i++) {
		const sfx_entry_t * const from = &((const sfx_entry_t *)(chunk + sizeof(sfx_head_t)))[i];

		_effects[i] = (entry_t){ .id = from->id, .fns = from->fns, .place = from->offset, .length = from->length,
		    .oct = from->oct, .tl = from->tl };
	}
	_effects_size = ((uint32_t)file.size - data + 1) & ~1UL;
	_ready = _room_read(&file, data, (uint32_t)file.size - data, 0, chunk);
	_effect_count = _ready ? count : 0;
	free(heap);
}

/* MonsterData::soundPath()'s last part, in capitals, and .SND. */
static void
_name_make(const char *folder, char name[13])
{
	const char *from = folder;
	uint32_t length = 0;

	for (const char *c = folder; *c != '\0'; c++) {
		if ((*c == '\\') || (*c == '/')) {
			from = c + 1;
		}
	}
	for (; (from[length] != '\0') && (length < 8); length++) {
		name[length] = ((from[length] >= 'a') && (from[length] <= 'z')) ? (from[length] - 'a' + 'A') : from[length];
	}
	memcpy(&name[length], ".SND", 5);
}

void
sound_level(const char *const *folders, unsigned count)
{
	struct {
		cdfs_path_entry_t file;
		uint32_t first, second;
	} kinds[SOUND_FOLDERS];

	if (!_ready) {
		return;
	}
	/* What plays from the monsters' room is stopped before it is written over. */
	for (uint32_t i = 0; i < VOICES; i++) {
		if ((_voices[i].key != KEY_NONE) && ((_voices[i].key & KEY_MONSTER) != 0)) {
			(void)scsp_sound_stop(i);
			_voices[i].key = KEY_NONE;
		}
	}
	memset(_monsters, 0, sizeof(_monsters));
	_figures.left_out = 0;
	if (count > SOUND_FOLDERS) {
		count = SOUND_FOLDERS;
	}

	uint8_t * const heap = malloc(CHUNK_SIZE);
	uint8_t * const chunk = (uint8_t *)((uintptr_t)heap | UNCACHED);
	const monster_head_t * const head = (const monster_head_t *)chunk;
	uint32_t place = _effects_size;

	if (heap == NULL) {
		return;
	}
	/* Each kind's first variants, and then as many second ones as there is room for. */
	for (uint32_t variant = 0; variant < VARIANTS; variant++) {
		for (uint32_t i = 0; i < count; i++) {
			char name[13];

			if (variant == 0) {
				kinds[i].first = kinds[i].second = 0;
				if (folders[i] == NULL) {
					continue;
				}
				_name_make(folders[i], name);
				if (!_head_read(name, &kinds[i].file, chunk, MONSTER_MAGIC)) {
					continue;
				}
				SAY("L %lu %s\n", (unsigned long)i, name);
				kinds[i].first = head->first;
				kinds[i].second = head->second;
			} else if ((kinds[i].second == 0) ||
			    (cd_block_sectors_read(kinds[i].file.starting_fad, chunk, SECTOR_SIZE) != 0)) {
				continue;
			}

			const uint32_t size = (variant == 0) ? kinds[i].first : kinds[i].second;
			const uint32_t before = (variant == 0) ? 0 : kinds[i].first;
			const uint32_t files = sizeof(monster_head_t) + before;

			if (size == 0) {
				continue;
			}
			if ((place + size) > _room_size) {
				for (uint32_t kind = 0; kind < KINDS; kind++) {
					_figures.left_out += (head->sounds[(kind * VARIANTS) + variant].length != 0) ? 1 : 0;
				}
				continue;
			}
			/* The entries before the reading, which takes the head's place in chunk. */
			for (uint32_t kind = 0; kind < KINDS; kind++) {
				const uint32_t n = (kind * VARIANTS) + variant;

				if (head->sounds[n].length != 0) {
					_monsters[i][n] = (entry_t){ .fns = head->sounds[n].fns, .place = place + head->sounds[n].offset - before,
					    .length = head->sounds[n].length, .oct = head->sounds[n].oct, .tl = head->sounds[n].tl };
				}
			}
			if (!_room_read(&kinds[i].file, files, size, place, chunk)) {
				for (uint32_t kind = 0; kind < KINDS; kind++) {
					_monsters[i][(kind * VARIANTS) + variant].length = 0;
				}
				continue;
			}
			place += (size + 1) & ~1UL;
		}
	}
	free(heap);
	_clock_read();
	if (_track != 0) {
		_music_start();
	}
}

static void
_voice_start(uint16_t key, const entry_t *entry, int volume, int pan)
{
	uint32_t slot = 0, oldest = 0;

	_clock_read();
	for (uint32_t i = 0; i < VOICES; i++) {
		if ((_voices[i].key == key) && ((_voices[i].tick == _tick) || ((_now - _voices[i].start) < AGAIN_US))) {
			return;
		}
	}
	/* A free slot, or else the one that started first. */
	for (uint32_t i = 0; i < VOICES; i++) {
		if ((_voices[i].key == KEY_NONE) || ((int32_t)(_voices[i].end - _now) <= 0)) {
			slot = i;
			break;
		}
		if ((_now - _voices[i].start) >= oldest) {
			oldest = _now - _voices[i].start;
			slot = i;
		}
	}

	const int32_t tl = entry->tl + HEADROOM_TL + ((volume < 0) ? (-volume / VOLUME_PER_TL) : 0);
	int32_t steps = ((pan < 0) ? -pan : pan) / PAN_PER_STEP;

	if (steps > PAN_STEPS) {
		steps = PAN_STEPS;
	}

	const scsp_sound_sample_t sample = { .address = _room[0].address + entry->place, .length = entry->length, .pcm8b = true };
	const scsp_sound_play_t play = {
		.oct = entry->oct, .fns = entry->fns, .level = (uint8_t)((tl > TL_MOST) ? TL_MOST : tl),
		.pan = (uint8_t)((steps == 0) ? 0 : (steps | ((pan < 0) ? PAN_LEFT_BIT : 0)))
	};

	if (scsp_sound_play((uint8_t)slot, &sample, &play) != SCSP_SOUND_OK) {
		_figures.refused++;
		return;
	}

	const uint32_t rate = ((SCSP_RATE >> -entry->oct) * (1024U + entry->fns)) >> 10;

	_voices[slot] = (voice_t){ .start = _now, .end = _now + (((uint32_t)entry->length * 1000U) / rate) * 1000U,
	    .tick = _tick, .key = key };
	_figures.played++;
	SAY("E %u %u %d %d\n", key, (unsigned)slot, volume, pan);
}

void
sound_play(unsigned effect, int volume, int pan)
{
	/* SFX.BIN's entries are by their ids. */
	uint32_t low = 0, high = _effect_count;

	while (low < high) {
		const uint32_t middle = (low + high) / 2;

		if (_effects[middle].id < effect) {
			low = middle + 1;
		} else {
			high = middle;
		}
	}
	if ((low == _effect_count) || (_effects[low].id != effect)) {
		_figures.absent++;
		return;
	}
	if (volume > VOLUME_SILENT) {
		_voice_start((uint16_t)effect, &_effects[low], volume, pan);
	}
}

void
sound_monster(unsigned folder_index, unsigned kind, unsigned variant, int volume, int pan)
{
	if ((folder_index >= SOUND_FOLDERS) || (kind >= KINDS) || (variant >= VARIANTS)) {
		_figures.absent++;
		return;
	}
	/* A second variant that didn't fit plays the first. */
	if (_monsters[folder_index][(kind * VARIANTS) + variant].length == 0) {
		variant = 0;
	}

	const uint32_t n = (kind * VARIANTS) + variant;

	if (_monsters[folder_index][n].length == 0) {
		_figures.absent++;
		return;
	}
	if (volume <= VOLUME_SILENT) {
		return;
	}

	const uint16_t key = (uint16_t)(KEY_MONSTER | (folder_index * SOUNDS) | n);

	_clock_read();
	for (uint32_t i = 0; i < VOICES; i++) {
		if ((_voices[i].key == key) && ((int32_t)(_voices[i].end - _now) > 0)) {
			return;
		}
	}
	_voice_start(key, &_monsters[folder_index][n], volume, pan);
}

bool
sound_playing(unsigned effect)
{
	_clock_read();
	for (uint32_t i = 0; i < VOICES; i++) {
		if ((_voices[i].key == effect) && ((int32_t)(_voices[i].end - _now) > 0)) {
			return true;
		}
	}
	return false;
}

void
sound_music(int track)
{
	const uint8_t disc = ((track >= 0) && (track < MUSIC_IDS)) ? _tracks[track] : 0;

	if (disc == _track) {
		return;
	}
	_track = disc;
	_going_on = false;
	if (!_ready) {
		return;
	}
	_clock_read();
	if (_track != 0) {
		_music_start();
	} else if (cd_block_cdda_pause() != 0) {
		_figures.refused++;
	}
}

void
sound_disc_take(void)
{
	/* The drive may still be on its way back from another read: the place is that one's then. */
	_held = _ready && (_track != 0) && (_going_on || ((cd_block_cdda_place_get(&_place) == 0) && (_place.track == _track)));
}

void
sound_disc_give(void)
{
	if (!_held) {
		return;
	}
	_held = false;
	_going_on = (cd_block_cdda_place_play(&_place) == 0);
	SAY("G %u %lu\n", _track, (unsigned long)_place.fad);
	if (!_going_on) {
		_figures.refused++;
	}
	/* The drive takes its time to come back: it isn't asked meanwhile whether it is paused. */
	_clock_read();
	_checked = _now;
}

void
sound_tick(void)
{
	cd_block_status_t status;

	_tick++;
	_clock_read();
	/* A voice that has ended is let go, so that the clock's wrap can't bring it back. */
	for (uint32_t i = 0; i < VOICES; i++) {
		if ((_voices[i].key != KEY_NONE) && ((int32_t)(_voices[i].end - _now) <= 0) && ((_now - _voices[i].start) >= AGAIN_US)) {
			_voices[i].key = KEY_NONE;
		}
	}
	/* The rest of the track plays once; what repeats the whole one after it is asked for when the drive plays again. */
	if (_going_on) {
		const int repeat = cd_block_cdda_place_repeat(&_place, CD_BLOCK_CDDA_REPEAT_FOREVER);

		_going_on = (repeat == CD_BLOCK_CDDA_WAIT);
		if (repeat < 0) {
			_figures.refused++;
		}
	}
	/* Paused with a track wanted: a read that sound_disc_take() wasn't told of, or a place that couldn't be gone back to.
	 * From the track's start. */
	if (_ready && (_track != 0) && ((_now - _checked) >= MUSIC_CHECK_US)) {
		_checked = _now;
		if ((cd_block_cmd_status_get(&status) == 0) && (status.cd_status == CD_STATUS_PAUSE)) {
			_music_start();
		}
	}
}

const sound_figures_t *
sound_figures_get(void)
{
	return &_figures;
}
