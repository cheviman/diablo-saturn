/**
 *    Name:         sound.h
 *    Description:  The game's sound: its effects and its monsters' on the SCSP's slots, its music as CD audio tracks.
 *                  The files are tools/packsound.py's (notes/sound.md).
 *
 *                  The program links Janus's sound driver (saturn_add_sound_driver), has called cpu_perf_init(), which the
 *                  clock here counts with, and calls all of this on the master.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The kinds of monster whose sounds a level may have, the first ones of its list. */
#define SOUND_FOLDERS		10

/* MonsterSound's order. */
#define SOUND_ATTACK		0
#define SOUND_HIT		1
#define SOUND_DEATH		2
#define SOUND_SPECIAL		3

typedef struct sound_figures {
	uint32_t played;
	uint32_t absent;	/* asked for and not in sound RAM */
	uint32_t refused;	/* commands the driver or the CD block didn't take */
	uint32_t left_out;	/* monsters' sounds that didn't fit at the last sound_level() */
} sound_figures_t;

/* The driver, and SFX.BIN into sound RAM. */
void sound_start(void);
/* The sounds of these kinds' folders in place of the ones before, read from the disc: each is MonsterData::soundPath()
 * ("zombie\zombie") or its last part, and may be NULL. */
void sound_level(const char *const *folders, unsigned count);
/* effect: SfxID. volume and pan are DevilutionX's, as snd_play_snd() gets them: volume 64 to a dB, 0 the loudest and
 * -6400 nothing (the user's own, -1600 to 0, is added four times over, as SoundSample::PlayWithVolumeAndPan does); pan
 * negative to the left, -6400 to 6400. */
void sound_play(unsigned effect, int volume, int pan);
/* folder_index: its place in sound_level()'s list; kind: SOUND_*; variant: 0 or 1. As in the game, not again while it
 * plays. */
void sound_monster(unsigned folder_index, unsigned kind, unsigned variant, int volume, int pan);
bool sound_playing(unsigned effect);
/* The CD's at the SCSP, EFSDL: 0 silence, 7 full, 6 dB from one to the next. */
void sound_music_level(unsigned level);
/* DevilutionX's _music_id, or -1 to stop. The same track again goes on as it is. */
void sound_music(int track);
/* Around a read of the disc while the music plays, which takes the pickup from it: the track goes on from where it was. */
void sound_disc_take(void);
void sound_disc_give(void);
/* Once a frame of the game. A read with no sound_disc_take() before it stops the music: this starts it again, from the
 * track's start. */
void sound_tick(void);
const sound_figures_t *sound_figures_get(void);

#ifdef __cplusplus
}
#endif
