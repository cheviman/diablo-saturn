/**
 *    Name:         title.h
 *    Description:  The title screen: the shareware's demon, its burning logo and the menu, at 640 x 448.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "../logic/choices.h"

/* The most sprites in a list: a page of the options has a letter each. */
#define TITLE_COMMANDS		380

#ifdef __cplusplus
extern "C" {
#endif

/* What the game puts in the title: its music and the options' screen. Without them (NULL) the title has no OPTIONS. */
typedef struct title_hooks {
	void (*loaded)(void);		/* the disc has been read, and is free for the music */
	void (*tick)(void);		/* once a field */
	void (*open)(void);		/* logic/choices.h's */
	bool (*press)(uint32_t raw);	/* the pad's buttons that have just been pressed, as Janus gives them */
	const options_page_t *(*page)(void);
	bool (*spanish)(void);		/* the language of now, which the options change */
} title_hooks_t;

/* Shows the title until something is chosen; `kept`: there is a saved game. True: go on with it. `room` is memory in the cartridge
 * that is free meanwhile, `size` its bytes. Leaves the screen off and the VDP2's and VDP1's memory free. */
bool title_run(bool kept, uint8_t *room, uint32_t size, const title_hooks_t *hooks);

#ifdef __cplusplus
}
#endif
