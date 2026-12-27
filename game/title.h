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

#ifdef __cplusplus
extern "C" {
#endif

/* Shows the title until something is chosen; `kept`: there is a saved game. True: go on with it. `room` is memory in the cartridge
 * that is free meanwhile, `size` its bytes. Leaves the screen off and the VDP2's and VDP1's memory free. */
bool title_run(bool kept, uint8_t *room, uint32_t size);

#ifdef __cplusplus
}
#endif
