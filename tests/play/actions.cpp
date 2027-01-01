/**
 *    Name:         actions.cpp
 *    Description:  What the pad has to be able to do, done with its buttons alone in the PC's game (tests/play/actions.sh): the spell book's
 *                  spells, telekinesis, gold, the scrolls that need a monster, the sections and the pause. It takes logic/bot.cpp's place, puts the things there, and
 *                  looks at what became of them. A disc built with PLAY_ACTIONS=ON plays the same (tests/play/drive-actions.sh).
 *    Version:      0.2.0
 *    Created:      28-12-2026
 *    Modified:     01-01-2027 (0.2.0: the blow that looks for nobody)
 *    Author:       Sebastian Toyos
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "automap.h"
#include "controls/plrctrls.h"
#include "control/control.hpp"
#include "track.h"
#include "cursor.h"
#include "inv.h"
#include "items.h"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "monster.h"
#include "options.h"
#include "panels/quest_log.hpp"
#include "panels/spell_book.hpp"
#include "diablo.h"
#include "player.h"
#include "qol/stash.h"
#include "spells.h"

#include "pad.h"
#ifdef DIABLO_UI
#include "ui.h"
#endif
#include "platform.h"

/* The disc has no output but the text in its memory. */
#ifdef PLAY_ACTIONS
#define Say platform_say
#else
#define Say std::printf
#endif

using namespace devilution;

namespace {

int Bad;

void Expect(const char *what, bool is)
{
	Say("%s %s\n", is ? "ok" : "FAILED", what);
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
	Say("FAILED no tile at %d\n", distance);
	Bad++;
	return from;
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


void ScrollPut()
{
	for (size_t i = 0; i < AllItemsList.size(); i++) {
		if (AllItemsList[i].iMiscId != IMISC_SCROLLT || AllItemsList[i].iSpell != SpellID::Lightning)
			continue;
		Item scroll;
		InitializeItem(scroll, static_cast<_item_indexes>(i));
		scroll._iStatFlag = true;
		Expect("a scroll fits", AutoPlaceItemInInventory(*MyPlayer, scroll));
		MyPlayer->CalcScrolls();
		return;
	}
	Expect("there is a scroll of lightning", false);
}

/* The game gives a book the colour of its spell, and every colour has to have its picture. */
void BooksPut()
{
	for (size_t i = 0; i < AllItemsList.size(); i++) {
		if (AllItemsList[i].iMiscId != IMISC_BOOK)
			continue;
		for (const item_cursor_graphic colour : { ICURS_BOOK_RED, ICURS_BOOK_BLUE, ICURS_BOOK_GREY }) {
			Item book;
			InitializeItem(book, static_cast<_item_indexes>(i));
			book._iCurs = colour;
			book._iStatFlag = true;
			Expect("a book fits", AutoPlaceItemInInventory(*MyPlayer, book));
#ifdef DIABLO_UI
			Expect("and has its picture", ui_item_sprite(CURSOR_FIRSTITEM + colour).width() > 1);
#endif
		}
		return;
	}
	Expect("there are books", false);
}

int Gold() { return CalculateGold(*MyPlayer); }

SpellID Ready() { return MyPlayer->_pRSpell; }

struct Step {
	uint32_t ticks, buttons;
	void (*before)();	/* as it begins */
	void (*after)();	/* when its ticks have gone */
};

void MonstersClear()
{
	ActiveMonsterCount = 0;
	for (auto &column : dMonster)
		for (auto &one : column)
			one = 0;
}

/* The steps' buttons are written before the place is known: these two stand for the way with free tiles and for the other. */
constexpr uint32_t AimAhead = 1u << 30, AimBack = 1u << 31, AimWalks = 1u << 29;
Direction AimWay;
Point AimFrom;
uint32_t AimButtons[2];
int AimNear = -1, AimFar = -1;

/* The hero goes to the nearest place with three free tiles one way and two the other. */
void AimFind()
{
	static constexpr struct {
		uint32_t buttons;
		Direction way;
	} Ways[] = { { PLATFORM_PAD_UP, Direction::North }, { PLATFORM_PAD_RIGHT, Direction::East },
		{ PLATFORM_PAD_UP | PLATFORM_PAD_RIGHT, Direction::NorthEast }, { PLATFORM_PAD_DOWN | PLATFORM_PAD_RIGHT, Direction::SouthEast } };
	static constexpr uint32_t Others[] = { PLATFORM_PAD_DOWN, PLATFORM_PAD_LEFT, PLATFORM_PAD_DOWN | PLATFORM_PAD_LEFT, PLATFORM_PAD_UP | PLATFORM_PAD_LEFT };

	MonstersClear();
	for (int i = 0; i < 4; i++) {
		const Point from = MyPlayer->position.tile;
		bool free = true;
		for (int step = -2; step <= 3; step++) {
			const Point at = from + Displacement(Ways[i].way) * step;
			free = free && (step == 0 || (PosOkPlayer(*MyPlayer, at)));
		}
		if (!free)
			continue;
		AimFrom = from;
		AimWay = Ways[i].way;
		AimButtons[0] = Ways[i].buttons;
		AimButtons[1] = Others[i];
		return;
	}
	Expect("there is a place to try the aim in", false);
}

/* Back to where it was found, standing. */
void AimBegin()
{
	Player &me = *MyPlayer;

	MonstersClear();
	dPlayer[me.position.tile.x][me.position.tile.y] = 0;
	me.position.tile = me.position.future = me.position.old = AimFrom;
	me.walkpath[0] = WALK_NONE;
	me.destAction = ACTION_NONE;
	StartStand(me, AimWay);
	me.occupyTile(AimFrom, false);
}

/* One that only waits, so many steps ahead; 0, none. */
int AimMonster(int steps)
{
	if (steps == 0)
		return -1;
	const Point at = MyPlayer->position.tile + Displacement(AimWay) * steps;
	Monster *const monster = AddMonster(at, Direction::South, 0, true);
	if (monster == nullptr)
		return -1;
	monster->mode = MonsterMode::Delay;
	monster->var2 = 1000;
	monster->hitPoints = monster->maxHitPoints = Fixed26_6::fromInt(5000);
	return static_cast<int>(monster->getId());
}

bool AimHurt(int monster) { return Monsters[monster].hitPoints < Monsters[monster].maxHitPoints; }

void AimPut(int near, int far)
{
	MonstersClear();
	pcursmonst = -1;
	AimNear = AimMonster(near);
	AimFar = AimMonster(far);
}

int Before, Mana;
int Blows;	/* the times the hero has begun one */
Point Was;
constexpr uint32_t Book = PLATFORM_PAD_L | PLATFORM_PAD_R;

const Step Steps[] = {
	{ 4, 0, [] {
		 MonstersClear();
		 /* On in the disc and off on the PC, whose games are from before the helps. */
		 GetOptions().Gameplay.autoGoldPickup.SetValue(false);
		 TargetSought = true;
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
	{ 2, PLATFORM_PAD_B, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("B closes the book, and nothing else", !SpellbookFlag && MyPlayer->_pmode == PM_STAND && MyPlayer->position.tile == Was); } },

	/* The two last spells. */
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("R goes back to the spell of before", Ready() == SpellID::Firebolt); } },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("and again to the other", Ready() == SpellID::Telekinesis); } },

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

	/* A scroll that needs a monster. */
	{ 2, 0, [] { ScrollPut(); }, nullptr },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_B, [] { for (int i = 0; i < MyPlayer->_pNumInv; i++) if (MyPlayer->InvList[i].isScroll()) pcursinvitem = static_cast<int8_t>(INVITEM_INV_FIRST + i); }, nullptr },
	{ 3, 0, nullptr, [] { Expect("B on a scroll of lightning makes it the ready spell", Ready() == SpellID::Lightning && MyPlayer->_pRSplType == SpellType::Scroll); } },

	/* The sections, one at a time. */
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("nothing is open", SectionNow() == -1); } },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("R goes from the inventory to the character", CharFlag && !invflag); } },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("to the spells", SpellbookFlag && !CharFlag); } },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("to the quests", QuestLogIsOpen && !SpellbookFlag); } },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("to the map, with the game stopped", AutomapActive && PauseMode != 0 && !QuestLogIsOpen); } },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("and round to the inventory, with it going on", invflag && !AutomapActive && PauseMode == 0); } },
	{ 2, PLATFORM_PAD_L, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("L goes the other way", AutomapActive); } },
	{ 2, PLATFORM_PAD_B, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("B closes the map and the game goes on", SectionNow() == -1 && PauseMode == 0); } },

	/* The character and the inventory, each on its side, with the three books. */
	{ 2, PLATFORM_PAD_Z, [] { BooksPut(); }, nullptr },
	{ 3, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_R, nullptr, nullptr },
	{ 3, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 20, 0, nullptr, [] { Expect("Z opens the inventory beside the character", CharFlag && invflag && SectionNow() == SectionInventory); } },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("and closes it alone", CharFlag && !invflag); } },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_L, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("L from both goes to the map", AutomapActive && !CharFlag && !invflag); } },
	{ 2, PLATFORM_PAD_B, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("and nothing is left open", SectionNow() == -1 && PauseMode == 0); } },

	/* Whom the pad points at. L: the hero turns and stays. */
	{ 2, 0, [] { AimFind(); AimPut(-1, 3); MyPlayer->_pdir = AimWay; }, nullptr },
	{ 1, 0, nullptr, [] { Expect("one that hits goes before one that is only looked at", pcursmonst == AimNear); } },
	{ 2, 0, [] { AimPut(-2, 3); MyPlayer->_pdir = AimWay; }, nullptr },
	{ 1, 0, nullptr, [] { Expect("who the hero faces goes before a nearer one behind", pcursmonst == AimFar); } },
	{ 3, AimAhead, [] { AimPut(-1, 3); }, [] { Expect("who is pointed at goes before one that hits", pcursmonst == AimFar); } },
	{ 3, AimBack, nullptr, [] { Expect("and the other way the other", pcursmonst == AimNear); } },
	{ 2, 0, nullptr, nullptr },
	/* And A goes for who is pointed at, past the one that hits. */
	{ 2, AimAhead | AimWalks | PLATFORM_PAD_A, [] { AimPut(-1, 3); Was = MyPlayer->position.tile; }, [] { Expect("A takes the one that is pointed at", pcursmonst == AimFar && LastPlayerAction == PlayerActionType::AttackMonsterTarget); } },
	{ 140, PLATFORM_PAD_A, nullptr, [] { Expect("walks up to it with the cross let go of, and hits it", AimHurt(AimFar) && !AimHurt(AimNear)); } },
	{ 20, 0, nullptr, nullptr },
	{ 2, 0, [] { AimBegin(); AimPut(1, -1); }, nullptr },
	{ 100, PLATFORM_PAD_A, nullptr, [] { Expect("with one each side, the one it faces", AimHurt(AimNear) && !AimHurt(AimFar)); } },
	{ 100, AimBack | AimWalks | PLATFORM_PAD_A, nullptr, [] { Expect("and another way with A held is the other", AimHurt(AimFar)); } },
	{ 20, 0, nullptr, nullptr },
	{ 3, AimAhead, [] { AimPut(-2, 0); }, [] { Expect("with nobody that way, the nearest", pcursmonst == AimNear); } },
	{ 4, 0, [] { MonstersClear(); }, [] { Expect("and with nobody at all, nobody", pcursmonst == -1); } },

	/* With no target looked for: A is a blow, and the hero goes to nobody. */
	{ 2, 0, [] { AimBegin(); TargetSought = false; MyPlayer->_pRSpell = SpellID::Invalid; AimPut(-1, 3); }, [] { Expect("without the search, who is behind or far isn't taken", pcursmonst == -1); } },
	{ 60, PLATFORM_PAD_A, nullptr, [] { Expect("the blow is to the air, with no step", MyPlayer->position.tile == AimFrom && MyPlayer->_pdir == AimWay && !AimHurt(AimNear) && !AimHurt(AimFar)); } },
	{ 60, AimBack | AimWalks | PLATFORM_PAD_A, nullptr, [] { Expect("and the cross turns it to the one that is there", AimHurt(AimNear) && MyPlayer->position.tile == AimFrom); } },
	{ 20, 0, nullptr, nullptr },
	{ 2, 0, [] { AimBegin(); AimPut(1, 0); }, [] { Expect("who is ahead is the one shown", pcursmonst == AimNear); } },
	{ 2, PLATFORM_PAD_A, [] { Blows = 0; }, nullptr },
	{ 20, 0, nullptr, [] { Expect("a press is one blow", Blows == 1); } },
	{ 100, PLATFORM_PAD_A, [] { Blows = 0; }, [] { Expect("and held it goes on", Blows >= 4 && AimHurt(AimNear)); } },
	{ 20, 0, nullptr, nullptr },
	/* Pressed in the middle of a step, which goes on with the cross held: the blow isn't lost. */
	{ 3, AimAhead | AimWalks, [] { AimBegin(); AimPut(0, 0); Blows = 0; }, nullptr },
	{ 2, AimAhead | AimWalks | PLATFORM_PAD_A, nullptr, nullptr },
	{ 24, AimAhead | AimWalks, nullptr, [] { Expect("a blow pressed while walking is given", Blows == 1); } },
	{ 20, 0, nullptr, [] { Expect("and the walk goes on", MyPlayer->position.tile != AimFrom); AimBegin(); TargetSought = true; } },
	/* The button is let go of while a window is open. */
	{ 2, PLATFORM_PAD_A, nullptr, nullptr },
	{ 2, PLATFORM_PAD_A | PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("a button let go of in a window is let go of", invflag && ControllerActionHeld == GameActionType_NONE); } },
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, nullptr },

	/* The pause's list. */
	{ 2, PLATFORM_PAD_START, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("the pause's third line is the character", PauseMode != 0 && PauseChoice == PauseSections + SectionCharacter); } },
	{ 2, PLATFORM_PAD_A, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("A opens it and the game goes on", CharFlag && PauseMode == 0); } },
	{ 2, PLATFORM_PAD_START, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_DOWN, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_A, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("another one closes the one there was", invflag && !CharFlag); } },
	{ 2, PLATFORM_PAD_START, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_UP, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_UP, nullptr, nullptr },
	{ 2, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_A, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("the map out of the pause", AutomapActive); } },
	{ 2, PLATFORM_PAD_B, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("goes back to it", !AutomapActive && PauseMode != 0); } },
	{ 2, PLATFORM_PAD_START, nullptr, nullptr },
	{ 2, 0, nullptr, [] { Expect("and START to the game", PauseMode == 0 && invflag); } },

	/* The map over the game. */
	{ 2, PLATFORM_PAD_Z, nullptr, nullptr },
	{ 3, 0, nullptr, nullptr },
	{ 2, PLATFORM_PAD_L, nullptr, nullptr },
	{ 2, PLATFORM_PAD_L | PLATFORM_PAD_START, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("L and START put it over the game, which goes on", MapOver && SectionNow() == -1 && PauseMode == 0); } },
	{ 2, PLATFORM_PAD_L, nullptr, nullptr },
	{ 2, PLATFORM_PAD_L | PLATFORM_PAD_START, nullptr, nullptr },
	{ 3, 0, nullptr, [] { Expect("and take it away", !MapOver && PauseMode == 0); } },
};

} // namespace

#ifdef PLAY_ACTIONS
extern "C" uint32_t play_actions_pad(uint32_t)
#else
uint32_t bot_pad(uint32_t)
#endif
{
	static size_t at;
	static uint32_t ticks;
	static PLR_MODE mode = PM_STAND;
	static int8_t frame;

	/* One after another has no tick in between: it is the picture's number that goes back. */
	if (MyPlayer->_pmode == PM_ATTACK && (mode != PM_ATTACK || MyPlayer->AnimInfo.currentFrame < frame))
		Blows++;
	mode = MyPlayer->_pmode;
	frame = MyPlayer->AnimInfo.currentFrame;

	/* They wake up by themselves, as no stone curse is on them, and would walk: one that stands and has just begun to wait doesn't. */
	if (ActiveMonsterCount > 0) {
		for (auto &column : dMonster)
			for (auto &one : column)
				one = 0;
	}
	for (const int id : { AimNear, AimFar }) {
		if (id < 0 || ActiveMonsterCount == 0)
			continue;
		Monster &monster = Monsters[id];
		monster.mode = MonsterMode::Delay;
		monster.var2 = 1000;
		monster.position.future = monster.position.old = monster.position.tile;
		dMonster[monster.position.tile.x][monster.position.tile.y] = static_cast<int16_t>(id + 1);
	}

	while (at < std::size(Steps)) {
		const Step &step = Steps[at];
		if (ticks == 0 && step.before != nullptr)
			step.before();
		if (ticks < step.ticks) {
			ticks++;
			uint32_t buttons = step.buttons & ~(AimAhead | AimBack | AimWalks);
			if ((step.buttons & (AimAhead | AimBack)) != 0)
				buttons |= AimButtons[(step.buttons & AimBack) != 0] | ((step.buttons & AimWalks) != 0 ? 0 : PLATFORM_PAD_L);
			return buttons;
		}
		if (step.after != nullptr)
			step.after();
		ticks = 0;
		at++;
	}
#ifdef PLAY_ACTIONS
	if (at == std::size(Steps)) {
		at++;
		Say("%s\n", Bad == 0 ? "PASSED" : "BAD");
	}
	return 0;
#else
	Say("%s\n", Bad == 0 ? "PASSED" : "BAD");
	std::fflush(stdout);
	std::_Exit(Bad == 0 ? 0 : 1);
#endif
}
