/**
 *    Name:         pad.h
 *    Description:  The Saturn's pad as the game's controls ask for it (patched-play/controls/plrctrls.cpp).
 *    Version:      0.3.0
 *    Created:      26-12-2026
 *    Modified:     01-01-2027 (0.2.0: MapOver; 0.3.0: TargetSought)
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstdint>

namespace devilution {

/* platform.h's buttons: the ones held in this tick, and the ones that weren't in the last. */
extern uint32_t PadHeld, PadPressed, PadReleased;

/* What L and R go through while one of them is open, one at a time. The map is a page of the pause. */
enum section : int8_t { SectionInventory, SectionCharacter, SectionSpells, SectionQuests, SectionMap, SectionCount };
constexpr const char *SectionNames[SectionCount] = { "Inventory", "Character", "Spells", "Quests", "Map" };
/* The one that is open, or -1. */
int SectionNow();

/* The level's map is over the game (game/chart.h): L held and START. */
extern bool MapOver;

/* What the pad is on in the pause, one line after the other: the sections are the ones above. */
enum pause_choice : uint8_t {
	PauseContinue,
	PauseSections,
	PauseMap = PauseSections + SectionMap,
	PauseOptions,
	PauseCount
};
extern pause_choice PauseChoice;

/* The attack looks for a monster and goes up to it, as the original's with a pad. Without it the button is a blow, to where the pad points or
 * the hero faces, whoever is there (https://github.com/cheviman/diablo-saturn/issues/14). The player chooses (logic/choices.cpp). */
extern bool TargetSought;

/* The hero hits where they are, without a step. */
bool PadStandGround();

/* The spell book's line the pad is on, of the page's seven, or -1 if none of its spells is known. A step up or down, or 0 when the page may
 * be another; and that line's spell becomes the ready one (patched-play/panels/spell_book.cpp). */
extern int SpellBookLine;
void SpellBookLineMove(int step);
bool SpellBookTake();

} // namespace devilution
