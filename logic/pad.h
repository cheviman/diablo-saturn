/**
 *    Name:         pad.h
 *    Description:  The Saturn's pad as the game's controls ask for it (patched-play/controls/plrctrls.cpp).
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstdint>

namespace devilution {

/* platform.h's buttons: the ones held in this tick, and the ones that weren't in the last. */
extern uint32_t PadHeld, PadPressed, PadReleased;

/* What the pad is on in the pause: one of its lines, or what the main panel has to click on: its left column from the top, and its right one. */
enum pause_choice : uint8_t {
	PauseContinue, PauseOptions,
	PauseCharacter, PauseQuests, PauseMap, PauseMenu,
	PauseInventory, PauseSpells, PauseSpell
};
extern pause_choice PauseChoice;

/* The hero hits where they are, without a step. */
bool PadStandGround();

/* The spell book's line the pad is on, of the page's seven, or -1 if none of its spells is known. A step up or down, or 0 when the page may
 * be another; and that line's spell becomes the ready one (patched-play/panels/spell_book.cpp). */
extern int SpellBookLine;
void SpellBookLineMove(int step);
bool SpellBookTake();

} // namespace devilution
