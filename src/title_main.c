/**
 *    Name:         title_main.c
 *    Description:  The title by itself, to see and to check it: shown as with a saved game, what was chosen goes out of the
 *                  serial port, and then a plain colour screen stands for what comes after.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <stdio.h>

#include <janus.h>
#include <dram-cart.h>

#include "bitmap.h"
#include "sci.h"
#include "title.h"

#define BACK_VRAM		VDP2_VRAM_ADDR(3, 0x1FFFE)	/* game/view.c's */
#define ROOM_SIZE		0x200000UL			/* half of the 4 MB cartridge */

static uint8_t _list[BITMAP_LIST_SIZE(TITLE_COMMANDS)] __aligned(DRAW_LIST_MEMORY_ALIGN);

void
user_init(void)
{
	vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_DOUBLE, VDP2_TVMD_HORZ_HIRESO_A, VDP2_TVMD_VERT_224);
	vdp2_scrn_back_color_set(BACK_VRAM, RGB1555(1, 0, 0, 0));
	vdp2_tvmd_display_set();
}

void
main(void)
{
	sci_fast();
	cpu_perf_init();
	dram_cart_init();

	if (dram_cart_id_get() != DRAM_CART_ID_4MIB) {
		printf("no 4 MB cartridge\nEND\n");
		while (true) {
		}
	}

	bitmap_list_memory_set(_list, sizeof(_list));

	void * const cart = dram_cart_area_get();
	const bool go_on = title_run(true, (uint8_t *)((uintptr_t)cart & 0x1FFFFFFF), ROOM_SIZE, NULL);

	printf("chosen: %s\nEND\n", go_on ? "continue" : "new game");
	/* The second state: dark blue if CONTINUE was chosen, dark green if NEW GAME. */
	vdp2_scrn_back_color_set(BACK_VRAM, go_on ? RGB1555(1, 0, 0, 12) : RGB1555(1, 0, 12, 0));
	while (true) {
		vdp2_sync();
		vdp2_sync_wait();
	}
}
