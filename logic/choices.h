/**
 *    Name:         choices.h
 *    Description:  What the player chooses for every game: the language, the volumes and what each button does (options.h is DevilutionX's own).
 *                  The title (game/title.c) and the pause (game/ui.cpp) show the same pages, each in its way.
 *    Version:      0.2.0
 *    Created:      27-12-2026
 *    Modified:     01-01-2027 (0.2.0: the target that is looked for)
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define OPTIONS_ROWS	10	/* a page's most */

/* What the game does by itself, if the player wants it. */
#define HELP_GOLD	1	/* the gold beside the hero is picked up */
#define HELP_BELT	2	/* what is drunk from the belt comes from the pack while there is the same there */
#define HELP_TARGET	4	/* the attack looks for a monster and goes up to it; without it, it is a blow to where the pad or the hero points */

/* The ones that are off until the player puts them on. */
#define HELPS_OFF_FIRST	HELP_TARGET

typedef struct options_row {
	const char *label;
	const char *value;	/* NULL: it is not one that is changed */
} options_row_t;

typedef struct options_page {
	const char *heading;
	uint32_t count, chosen;
	bool pad;	/* its first rows are platform.h's buttons, in their order: the pad is shown, with the chosen one lit */
	options_row_t rows[OPTIONS_ROWS];
} options_page_t;

/* Only reads them, for what is shown before the game: true, it goes in Spanish. options_load() does it if nobody has. */
bool options_read(void);
/* Once, when the sound and the texts are there: the ones kept, or the first ones, and they are put to work. */
void options_load(void);
void options_open(void);
/* The buttons that have just been pressed, platform.h's: up and down, left and right to change, A, C or START to choose, B to go back.
 * What is changed works at once. False: it has been closed, and what changed is kept. */
bool options_press(uint32_t pressed);
/* As START in the pause, which closes it from anywhere. */
void options_close(void);
bool options_opened(void);
/* The letter of the button that does what platform.h's `button`, one of A to R, does at first. */
char options_button(uint32_t button);
const options_page_t *options_page(void);
/* Whether the last ones that had to be kept weren't. */
bool options_lost(void);

#ifdef __cplusplus
}
#endif
