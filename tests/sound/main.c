/**
 *    Name:         main.c
 *    Description:  game/sound.c on a disc: the music alone, then effects one at a time, then both with a list of effects every
 *                  half second. Each sound asked for is said on the serial port, where the emulator notes the frame: run.py
 *                  finds it in the recorded audio there.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>
#include <stdlib.h>

#include <janus.h>
#include <cd-block.h>
#include <fs/cd/cdfs.h>

#include "sci.h"
#include "sound.h"

/* The loop's turns a second: one every 2 fields. */
#define TICKS_SECOND		30
#define APART			45
#define COUNT_OF(a)		(sizeof(a) / sizeof((a)[0]))

typedef struct event {
	int16_t effect;		/* SfxID, or -1: a monster's */
	uint8_t folder, kind, variant;
	int16_t volume, pan;
} event_t;

/* SfxID numbers (Source/sound_effect_enums.h). */
enum {
	Walk = 0, ShootBow = 1, Swing = 3, ChestOpen = 9, DoorOpen = 11, ItemSwordFlip = 29, ItemGold = 30, CastHealing = 62,
	Warrior14 = 681, Warrior35 = 708, Warrior69 = 742, Unknown = 600
};

static const char * const _folders[] = { "zombie\\zombie", "skelaxe\\sklax", "falsword\\fall", "bat\\bat" };
static const char * const _many[] = {
	"zombie\\zombie", "skelaxe\\sklax", "falsword\\fall", "bat\\bat", "falspear\\phall", "scav\\scav", "skelbow\\sklbw",
	"skelsd\\sklsr"
};

static const event_t _alone[] = {
	{ Walk, 0, 0, 0, 0, 0 }, { Swing, 0, 0, 0, 0, 0 }, { DoorOpen, 0, 0, 0, 0, 0 }, { ItemGold, 0, 0, 0, 0, 0 },
	{ ItemSwordFlip, 0, 0, 0, 0, 0 }, { CastHealing, 0, 0, 0, 0, 0 }, { Warrior35, 0, 0, 0, 0, 0 },
	{ ChestOpen, 0, 0, 0, 0, 0 }, { Warrior69, 0, 0, 0, 0, 0 }, { ShootBow, 0, 0, 0, 0, 0 },
	{ -1, 0, SOUND_ATTACK, 0, 0, 0 }, { -1, 0, SOUND_HIT, 0, 0, 0 }, { -1, 0, SOUND_DEATH, 0, 0, 0 },
	{ -1, 0, SOUND_DEATH, 1, 0, 0 }, { -1, 1, SOUND_ATTACK, 1, 0, 0 }, { -1, 2, SOUND_SPECIAL, 0, 0, 0 },
	{ -1, 3, SOUND_DEATH, 0, 0, 0 },
	/* The same swing 20 dB down, to the left, and to the right. */
	{ Swing, 0, 0, 0, -1280, 0 }, { Swing, 0, 0, 0, 0, -6400 }, { Swing, 0, 0, 0, 0, 6400 },
	{ Unknown, 0, 0, 0, 0, 0 },
};

static const event_t _list[] = {
	{ Walk, 0, 0, 0, 0, 0 }, { Swing, 0, 0, 0, 0, 0 }, { -1, 0, SOUND_HIT, 0, -256, 768 }, { ItemGold, 0, 0, 0, -512, -768 },
	{ -1, 1, SOUND_DEATH, 0, -640, 1536 }, { DoorOpen, 0, 0, 0, 0, 0 }, { -1, 2, SOUND_ATTACK, 1, 0, 0 },
	{ Warrior14, 0, 0, 0, 0, 0 }, { ChestOpen, 0, 0, 0, 0, 0 }, { -1, 3, SOUND_HIT, 1, -1280, 2304 },
};

static cpu_perf_t _cost;
static uint32_t _ticks, _sum, _worst, _calls, _play_worst;

static void
_tick(void)
{
	cpu_perf_clear(&_cost);
	cpu_perf_start(&_cost);
	sound_tick();
	cpu_perf_stop(&_cost);

	const uint32_t us = cpu_perf_us_get(&_cost);

	_sum += us;
	_calls++;
	if (us > _worst) {
		_worst = us;
	}
	vdp2_tvmd_vblank_in_next_wait(2);
	_ticks++;
}

static void
_play(const event_t *event)
{
	cpu_perf_clear(&_cost);
	cpu_perf_start(&_cost);
	if (event->effect >= 0) {
		sound_play((unsigned)event->effect, event->volume, event->pan);
	} else {
		sound_monster(event->folder, event->kind, event->variant, event->volume, event->pan);
	}
	cpu_perf_stop(&_cost);

	const uint32_t us = cpu_perf_us_get(&_cost);

	if (us > _play_worst) {
		_play_worst = us;
	}
}

static void
_wait(uint32_t ticks)
{
	while (ticks-- != 0) {
		_tick();
	}
}

static void
_figures_say(const char *when)
{
	const sound_figures_t * const figures = sound_figures_get();

	printf("F %s played %lu absent %lu refused %lu left_out %lu\n", when, (unsigned long)figures->played,
	    (unsigned long)figures->absent, (unsigned long)figures->refused, (unsigned long)figures->left_out);
	printf("T %s ticks %lu mean %lu us worst %lu us, play worst %lu us\n", when, (unsigned long)_calls,
	    (unsigned long)((_calls != 0) ? (_sum / _calls) : 0), (unsigned long)_worst, (unsigned long)_play_worst);
	_sum = _worst = _calls = _play_worst = 0;
}

void
user_init(void)
{
	vdp2_scrn_back_color_set(VDP2_VRAM_ADDR(0, 0x1FFFE), RGB1555(1, 0, 0, 8));
	vdp2_tvmd_display_set();
	vdp2_sync();
	vdp2_sync_wait();
}

int
main(void)
{
	cpu_perf_t load;

	sci_fast();
	cpu_perf_init();
	printf("START\n");
	cpu_perf_clear(&load);
	cpu_perf_start(&load);
	sound_start();
	cpu_perf_stop(&load);
	printf("L start %lu ms\n", (unsigned long)(cpu_perf_us_get(&load) / 1000));
	cpu_perf_clear(&load);
	cpu_perf_start(&load);
	sound_level(_folders, COUNT_OF(_folders));
	cpu_perf_stop(&load);
	printf("L level of 4 %lu ms\n", (unsigned long)(cpu_perf_us_get(&load) / 1000));
	_wait(TICKS_SECOND);

	printf("M 0\n");
	sound_music(0);
	_wait(6 * TICKS_SECOND);
	sound_music(-1);
	printf("M -1\n");
	_figures_say("music");
	_wait(2 * TICKS_SECOND);

	for (uint32_t i = 0; i < COUNT_OF(_alone); i++) {
		printf("E %d %u %u %u %d %d\n", _alone[i].effect, _alone[i].folder, _alone[i].kind, _alone[i].variant, _alone[i].volume,
		    _alone[i].pan);
		_play(&_alone[i]);
		_wait(APART);
	}
	_figures_say("alone");

	printf("M 1\n");
	sound_music(1);
	for (uint32_t i = 0; i < 40; i++) {
		_play(&_list[i % COUNT_OF(_list)]);
		_wait(TICKS_SECOND / 2);
	}
	_figures_say("both");

	/* More at once than there are voices, each twice. */
	for (uint32_t i = 0; i < 2 * COUNT_OF(_alone); i++) {
		_play(&_alone[(i / 2) % COUNT_OF(_alone)]);
	}
	_wait(3 * TICKS_SECOND);
	_figures_say("burst");

	_play(&_alone[5]);
	printf("P playing %d", sound_playing(CastHealing));
	_wait(APART);
	printf(" then %d\n", sound_playing(CastHealing));

	/* A level of 8 kinds while the music plays: it starts again. */
	cpu_perf_clear(&load);
	cpu_perf_start(&load);
	sound_level(_many, COUNT_OF(_many));
	cpu_perf_stop(&load);
	printf("L level of 8 %lu ms\n", (unsigned long)(cpu_perf_us_get(&load) / 1000));
	_figures_say("level8");
	printf("W level\n");
	_wait(4 * TICKS_SECOND);
	/* A read of the game's own takes the drive's head: sound_tick() starts the music again. */
	cdfs_path_entry_t file;
	static uint8_t sector[2048] __aligned(4);

	if (cdfs_path_find("SFX.BIN", &file) == 0) {
		(void)cd_block_sectors_read(file.starting_fad, sector, sizeof(sector));
	}
	printf("W read\n");
	_wait(4 * TICKS_SECOND);
	sound_music(-1);
	_wait(TICKS_SECOND);
	printf("G 8\n");
	for (uint32_t i = 0; i < 8; i++) {
		printf("E -1 %lu 0 0 0 0\n", (unsigned long)i);
		sound_monster(i, SOUND_ATTACK, 0, 0, 0);
		_wait(APART);
	}
	_figures_say("end");
	printf("END\n");
	while (true) {
		vdp2_tvmd_vblank_in_next_wait(1);
	}
}
