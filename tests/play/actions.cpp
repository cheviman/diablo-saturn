/**
 *    Name:         actions.cpp
 *    Description:  What the pad has to be able to do, done with its buttons alone in the PC's game (tests/play/actions.sh): the spell book's
 *                  spells, telekinesis, gold, and the scrolls that need a monster. It takes logic/bot.cpp's place, puts the things there, and
 *                  looks at what became of them.
 *    Version:      0.1.0
 *    Created:      28-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "control/control.hpp"
#include "cursor.h"
#include "inv.h"
#include "items.h"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "monster.h"
#include "options.h"
#include "panels/spell_book.hpp"
#include "player.h"
#include "qol/stash.h"
#include "spells.h"

#include "pad.h"
#include "platform.h"

using namespace devilution;

namespace {

int Bad;

void Expect(const char *what, bool is)
{
	std::printf("%s %s\n", is ? "ok" : "FAILED", what);
	Bad += is ? 0 : 1;
}

/* A free tile that is lit and in sight, `distance` steps from the hero. */
Point TileAt(int distance)
{
	const Point from = MyPlayer->position.tile;
	for (int x = from.x - distance; x <= from.x + distance; x++) {
		for (int y = from.y - distance; y <= from.y + distance; y++) {
			const Point at { x, y };
			if (from.WalkingDistance(at) == distance && InDungeonBounds(at) && (dFlags[x][y] & DungeonFlag::Lit) != DungeonFlag::None && !IsTileSolid(at)
			    && !IsTileOccupied(at) && dItem[x][y] == 0 && FindObjectAtPosition(at) == nullptr && LineClearMissile(from, at))
				return at;
		}
	}
	std::printf("FAILED no tile at %d\n", distance);
	std::exit(1);
}

void GoldPut(Point at, int value)
{
	Item gold;
	InitializeItem(gold, IDI_GOLD);
	MakeGoldStack(gold, value);
	gold._iSeed = 1000 + value;
	gold.selectionRegion = SelectionRegion::Bottom;
	PlaceItemInWorld(std::move(gold), at);
}

/* On the floor beside a wall the last look can't be this one's: every item but the hero's goes. */
void FloorClear()
{
	while (ActiveItemCount > 0) {
		const int item = ActiveItems[0];
		dItem[Items[item].position.x][Items[item].position.y] = 0;
		DeleteItem(0);
	}
}


int Gold() { return CalculateGold(*MyPlayer); }

SpellID Ready() { return MyPlayer->_pRSpell; }

struct Step {
	uint32_t ticks, buttons;
	void (*before)();	/* as it begins */
	void (*after)();	/* when its ticks have gone */
};

int Before, Mana;
Point Was;
constexpr uint32_t Book = PLATFORM_PAD_L | PLATFORM_PAD_R;

const Step Steps[] = {
	{ 4, 0, [] {
		 ActiveMonsterCount = 0;
		 for (auto &column : dMonster)
			 for (auto &one : column)
				 one = 0;
		 FloorClear();
		 for (const SpellID spell : { SpellID::Firebolt, SpellID::Healing, SpellID::Telekinesis }) {
			 MyPlayer->_pMemSpells |= GetSpellBitmask(spell);
			 MyPlayer->_pSplLvl[static_cast<size_t>(spell)] = 5;
		 }
		 MyPlayer->_pMana = MyPlayer->_pMaxMana = Fixed26_6::fromInt(200);
		 MyPlayer->_pManaBase = MyPlayer->_pMaxManaBase = Fixed26_6::fromInt(200);
	 }, nullptr },

	/* The book. */
	{ 2, Book, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("the book opens on a line with a spell", SpellbookFlag && SpellBookLine == 0); Was = MyPlayer->position.tile; } },
	{ 2, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("down goes to the next spell", SpellBookLine == 1); } },
	{ 2, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("and over the ones that aren't known", SpellBookLine == 4); } },
	{ 2, PLATFORM_PAD_UP, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_A, nullptr, nullptr },
	{ 4, 0, nullptr, [] { Expect("A makes it the ready spell", Ready() == SpellID::Firebolt && MyPlayer->_pRSplType == SpellType::Spell);
		 Expect("and the hero does nothing else", MyPlayer->_pmode == PM_STAND && MyPlayer->position.tile == Was); } },
	{ 2, PLATFORM_PAD_RIGHT, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("another page, on its spell", SpellbookTab == 1 && SpellBookLine == 2); } },
	{ 2, PLATFORM_PAD_A, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("telekinesis is ready", Ready() == SpellID::Telekinesis); } },
	{ 2, Book, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("the book closes", !SpellbookFlag); } },

	/* Telekinesis. */
	/* What falls can be taken once it lies there. */
	{ 30, 0, [] { FloorClear(); GoldPut(TileAt(4), 77); Before = Gold(); }, nullptr },
	{ 2, PLATFORM_PAD_C, nullptr, nullptr },
	{ 30, 0, nullptr, [] { Expect("telekinesis brings what is 4 steps away", Gold() == Before + 77 && pcurs == CURSOR_HAND); } },
	{ 2, 0, [] { FloorClear(); Mana = MyPlayer->_pMana.raw(); ActiveObjectCount = 0; for (auto &column : dObject) for (auto &one : column) one = 0; }, nullptr },
	{ 2, PLATFORM_PAD_C, nullptr, nullptr },
	{ 30, 0, nullptr, [] { Expect("with nothing to take it isn't cast", MyPlayer->_pMana.raw() >= Mana && pcurs == CURSOR_HAND); } },

	/* The gold beside who walks. The game is as the recorded ones: the help is off until it is put on. */
	{ 1, 0, [] { Before = Gold(); Was = MyPlayer->position.tile; for (int x = -2; x <= 2; x++) for (int y = -2; y <= 2; y++) {
			 const Point at = Was + Displacement { x, y };
			 if ((x | y) != 0 && !IsTileSolid(at) && dItem[at.x][at.y] == 0)
				 GoldPut(at, 10);
		 } }, nullptr },
	{ 12, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 12, PLATFORM_PAD_UP, nullptr, nullptr },
	{ 6, 0, nullptr, [] { Expect("the gold stays where it is with the help off", Gold() == Before); GetOptions().Gameplay.autoGoldPickup.SetValue(true); } },
	{ 12, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 12, PLATFORM_PAD_UP, nullptr, nullptr },
	{ 6, 0, nullptr, [] { Expect("and with it comes by itself", Gold() > Before); } },

	/* Gold in the inventory: the hand is put on it by where it is. */
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("the inventory opens", invflag); Before = Gold(); } },
	{ 2, PLATFORM_PAD_B, [] { for (int i = 0; i < MyPlayer->_pNumInv; i++) if (MyPlayer->InvList[i]._itype == ItemType::Gold) pcursinvitem = static_cast<int8_t>(INVITEM_INV_FIRST + i); }, nullptr },
	{ 3, 0, nullptr, [] { Expect("B on gold opens nothing", !DropGoldFlag && Gold() == Before); } },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("the inventory closes", !invflag); } },
};

} // namespace

uint32_t bot_pad(uint32_t)
{
	static size_t at;
	static uint32_t ticks;

	while (at < std::size(Steps)) {
		const Step &step = Steps[at];
		if (ticks == 0 && step.before != nullptr)
			step.before();
		if (ticks < step.ticks) {
			ticks++;
			return step.buttons;
		}
		if (step.after != nullptr)
			step.after();
		ticks = 0;
		at++;
	}
	std::printf("%s\n", Bad == 0 ? "PASSED" : "BAD");
	std::fflush(stdout);
	std::_Exit(Bad == 0 ? 0 : 1);
}
