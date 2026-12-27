/**
 *    Name:         platform.h
 *    Description:  What the logic's measurement asks of the machine it runs on.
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

extern const uint8_t *platform_data(void);
/* The first sector's place after it, the cartridge's to the end: the Saturn only. */
extern uint8_t *platform_room(void);
extern void platform_say(const char *format, ...) __attribute__((format(printf, 1, 2)));
extern void platform_stop(void) __attribute__((noreturn));
/* A clock in microseconds, from its last start. */
extern void platform_time_start(void);
extern uint32_t platform_time_us(void);
/* The bytes malloc has given and not got back. */
extern uint32_t platform_heap(void);
/* The buttons held as tick `tick` begins, of the ones below. */
extern uint32_t platform_pad(uint32_t tick);
/* A number that is another one each time the game is started. */
extern uint32_t platform_seed(void);
/* Memory between two levels, PLATFORM_SCRATCH bytes at the most: the last of the place where a level's pictures are. */
extern uint8_t *platform_scratch(uint32_t size);
/* Where the levels left behind are kept. */
extern uint8_t *platform_store(uint32_t *size);
/* The one saved game of this program. What became of the writing, in words; and whether there was one of that size. */
extern const char *platform_save_write(const void *data, uint32_t size);
extern bool platform_save_read(void *data, uint32_t size);
/* The title, before anything is drawn, and whether the game that was kept goes on. A game that plays itself has none. */
extern bool platform_title(bool kept);
/* UI.BIN, there for the whole game: with DIABLO_UI only. */
extern const uint8_t *platform_ui(void);
/* The tables' files, there only until the game has read them. */
extern const uint8_t *platform_tables(void);
extern void platform_tables_done(void);

#define PLATFORM_SCRATCH	0x40000
/* The end of platform_room()'s place, and the bytes malloc still has: the Saturn only. */
extern uint8_t *platform_room_end(void);
extern uint32_t platform_heap_left(void);

#define PLATFORM_PAD_UP		0x0001
#define PLATFORM_PAD_DOWN	0x0002
#define PLATFORM_PAD_LEFT	0x0004
#define PLATFORM_PAD_RIGHT	0x0008
#define PLATFORM_PAD_A		0x0010
#define PLATFORM_PAD_B		0x0020
#define PLATFORM_PAD_C		0x0040
#define PLATFORM_PAD_X		0x0080
#define PLATFORM_PAD_Y		0x0100
#define PLATFORM_PAD_Z		0x0200
#define PLATFORM_PAD_L		0x0400
#define PLATFORM_PAD_R		0x0800
#define PLATFORM_PAD_START	0x1000

/* The last event the game sent itself, an interface_mode, or -1: a level that is left for another. */
extern int logic_event;
/* The logic itself, logic/main.cpp or logic/play.cpp. */
extern void logic_run(void);
/* What a program with a picture does around it (game/scene.cpp); logic/nopicture.cpp has them empty. None may change the game's
 * state: the sums say it. The level's kinds of monster are known and no monster is made yet; the level is made; a scene
 * starts; a tick is about to run, and is waited for; a scene has ended. */
extern void logic_kinds_ready(void);
extern void logic_level_ready(void);
extern void logic_scene_start(void);
extern void logic_wait(void);
extern void logic_scene_end(void);
/* The level, if there is one, is about to go: nothing of it may be read after. `cut` is the picture until the next one: 0 a new game's,
 * 1 a dungeon's, 2 the town's. */
extern void logic_level_leave(int cut);

#ifdef __cplusplus
}
#endif
