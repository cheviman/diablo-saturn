/**
 *    Name:         ui.h
 *    Description:  DevilutionX's panels drawn on plain 8 bit surfaces that somebody else puts on the screen.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* The window is the top UI_WINDOW_H rows of the original's 640 x 480 screen. The sections' line and the HUD, planes of this port's own, are
 * over it: the pad has no use for the original's panel. */
#define UI_WIDTH	640
#define UI_WINDOW_H	352
#define UI_TABS_H	24
#define UI_HUD_H	56

/* An orb's picture (tools/orbs.py), and how many of its first rows change with what is in it. */
#define UI_ORB_WIDTH	112
#define UI_ORB_HEIGHT	136
#define UI_ORB_ROWS	83
/* The small one, in the HUD's plane. */
#define UI_ORB_SMALL_WIDTH	36
#define UI_ORB_SMALL_HEIGHT	44
#define UI_ORB_SMALL_ROWS	27

/* The parts of the HUD that go elsewhere when the orbs are shown, ui_boxes of its plane. */
#define UI_SPELL_BOX	{ 56, 0, 56, 56 }
#define UI_BELT_BOX	{ 116, 26, 232, 28 }
#define UI_INFO_BOX	{ 352, 0, 232, 56 }

/* What ui_draw() says it redrew. */
#define UI_WINDOW	1u
#define UI_HUD		2u
#define UI_TABS		4u

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
	int x, y, w, h;
} ui_box;

/* The part of the window with anything in it; w = 0: nothing is open. */
extern ui_box ui_window_box;
/* The part of the HUD that the last ui_draw() changed; w = 0: nothing did. */
extern ui_box ui_hud_box;
/* The same, cell by cell: bit x of row y is the 8 x 8 cell (x, y), 80 x 7 of them: the box of two parts that are far from
 * each other is the whole width, the cells are not. */
extern uint32_t ui_hud_cells[UI_HUD_H / 8][3];
/* The index that stands for an opaque black: dot 0 is transparent. */
extern uint8_t ui_black;
/* The one that stands for 254, which is the VDP2's shadow code in a sprite (tools/packui.py's DARK). */
extern uint8_t ui_dark;

/* Once, after the tables are read and before the game is made. `assets` is UI.BIN and stays there for the whole game. */
extern void ui_start(const uint8_t *assets);
/* Draws what has changed since the last call. Both buffers keep their dots from one call to the next. */
extern uint32_t ui_draw(uint8_t *window, uint8_t *hud);
/* The sections' line, when ui_draw() says UI_TABS: whether it is shown, and its dots. Only the parts of `dots` that ui_tabs_cells then
 * names are written, as ui_hud_cells does: the rest is what it was. */
extern uint32_t ui_tabs_cells[UI_TABS_H / 8][3];
extern bool ui_tabs_shown(void);
extern void ui_tabs_draw(uint8_t *dots);
/* The life and the mana in the two large orbs, and not in the plane's small ones: nothing is open that would lie under them. */
extern bool ui_orbs_shown(void);
/* The HUD's words would lie over the pause's. */
extern bool ui_orbs_alone(void);
/* Both pictures, only the rows that are others now. ui_orbs_lost(): they aren't in that memory any more. */
extern void ui_orbs_draw(uint8_t *life, uint8_t *mana);
extern void ui_orbs_lost(void);
/* The window's dots are all 0 again: the next ui_draw() draws what is open in it anew. */
extern void ui_window_lost(void);
/* The quest text has scrolled out: the game closes it (qtextflag), as the original's drawing does by itself. */
extern bool ui_qtext_done(void);

#ifdef __cplusplus
}

#include <string_view>

#include "engine/clx_sprite.hpp"
#include "engine/point.hpp"
#include "engine/rectangle.hpp"
#include "engine/surface.hpp"

namespace devilution {

/* What tools/make_ui.py's copies of DevilutionX's files call. */
const uint8_t *ui_file(std::string_view path, size_t *size);
void ui_icon_draw(const Surface &out, Point position, int frame, bool large, const uint8_t *trn);
ClxSprite ui_item_sprite(int cursId);
/* Where the HUD's words about what the hero is before go. */
Rectangle ui_info_box(int height);
void ui_draw_checker(const Surface &out, Point position, ClxSprite clx);

/* In those copies. */
void ui_char_background();
void ui_char_bake(const Surface &out);
void ui_char_words(const Surface &out);
uint32_t ui_char_signature();
void ui_dur_icons_load();
bool ui_level_button();
int ui_quest_selected();
bool ui_store_full();
const char *ui_msg_poll(int *width, int *height);
uint32_t ui_qtext_id();
/* The window's row that the surface which is being drawn on begins at. */
int ui_window_top();
int ui_qtext_scroll();
void ui_qtext_content(const Surface &out);

} // namespace devilution
#endif
