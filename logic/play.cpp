/**
 *    Name:         play.cpp
 *    Description:  The game: a hero, the pad, and one level after the other as the original goes from one to the next.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdint>
#include <cstring>

#include "automap.h"
#include "controls/control_mode.hpp"
#include "controls/plrctrls.h"
#include "control/control.hpp"
#include "cursor.h"
#include "dead.h"
#include "diablo.h"
#include "effects.h"
#include "engine/random.hpp"
#include "game_mode.hpp"
#include "headless_mode.hpp"
#include "interfac.h"
#include "inv.h"
#include "items.h"
#include "levels/gendung.h"
#include "levels/setmaps.h"
#include "loadsave.h"
#include "levels/trigs.h"
#include "lighting.h"
#include "minitext.h"
#include "missiles.h"
#include "monster.h"
#include "msg.h"
#include "multi.h"
#include "objects.h"
#include "pfile.h"
#include "player.h"
#include "portal.h"
#include "quests.h"
#include "panels/quest_log.hpp"
#include "panels/spell_list.hpp"
#include "qol/stash.h"
#include "spells.h"
#include "stores.h"
#include "towners.h"
#include "track.h"
#include "utils/utf8.hpp"

#include "base.h"
#include "pad.h"
#include "platform.h"
#ifdef DIABLO_UI
#include "../game/ui.h"
#endif
#include "kept.h"
#include "choices.h"
#include "sounds.h"
#include "store.h"

#ifndef PLAY_LEVEL
#define PLAY_LEVEL 0	/* where the hero starts: the town */
#endif

namespace devilution {
namespace {

constexpr size_t MonstersMost = 100;	/* a level's, what the tick's time allows */
constexpr unsigned SumTicks = 100;
xoshiro128plusplus Seeds;

/* What the last ticks took: said with the sum. */
uint32_t TickSum, TickWorst;

/* DoLoad (interfac.cpp): the level left is kept and the one the hero goes to is made or brought back. */
void LevelEnter(interface_mode mode)
{
	Player &player = *MyPlayer;
	lvl_entry entry = ENTRY_MAIN;
	const bool first = mode == WM_DIABNEWGAME;

	platform_time_start();
	/* PickCutscene's (interfac.cpp), of the ones there are. */
	const bool town = mode == WM_DIABPREVLVL ? currlevel == 1 : mode != WM_DIABSETLVL && mode != WM_DIABRTNLVL && player.plrlevel == 0;
	logic_level_leave(first ? 0 : town ? 2 : 1);
	SoundsLevelLeave();
	if (first) {
		player.pOriginalCathedral = true;
		FreeGameMem();
		pfile_remove_temp_files();
	} else {
		if (mode == WM_DIABSETLVL) {
			ReturnLevel = GetMapReturnLevel();
			ReturnLevelType = GetLevelType(ReturnLevel);
			ReturnLvlPosition = GetMapReturnPosition();
		}
		pfile_save_level();
		FreeGameMem();
	}
	switch (mode) {
	case WM_DIABNEWGAME:
		break;
	case WM_DIABPREVLVL:
		currlevel--;
		entry = ENTRY_PREV;
		break;
	case WM_DIABSETLVL:
		setlevel = true;
		leveltype = setlvltype;
		currlevel = static_cast<uint8_t>(setlvlnum);
		entry = ENTRY_SETLVL;
		break;
	case WM_DIABRTNLVL:
		setlevel = false;
		currlevel = GetMapReturnLevel();
		entry = ENTRY_RTNLVL;
		break;
	case WM_DIABWARPLVL:
		GetPortalLevel();
		entry = ENTRY_WARPLVL;
		break;
	case WM_DIABTOWNWARP:
	case WM_DIABTWARPUP:
		setlevel = false;
		currlevel = player.plrlevel;
		entry = mode == WM_DIABTOWNWARP ? ENTRY_TWARPDN : ENTRY_TWARPUP;
		break;
	default:
		setlevel = false;
		currlevel = player.plrlevel;
		break;
	}
	if (!setlevel)
		leveltype = GetLevelType(currlevel);

	Check("the level", LoadGameLevel(first, entry));
	if (ActiveMonsterCount > MonstersMost)
		MonstersCut(MonstersMost);
	NetSendCmdLocParam2(true, CMD_PLAYER_JOINLEVEL, player.position.tile, player.plrlevel, player.plrIsOnSetLevel ? 1 : 0);
	platform_say("level %d made: %lu us, heap %lu, sum %08lx\n", currlevel, static_cast<unsigned long>(platform_time_us()),
	    static_cast<unsigned long>(platform_heap()), static_cast<unsigned long>(Sum()));
	logic_level_ready();
	SoundsLevelReady();
	if (!first && leveltype == DTYPE_TOWN)
		GameSave();
	logic_scene_start();
}

/* NetInit (multi.cpp) and StartGame (diablo.cpp), with a hero that is new. */
void GameNew(uint32_t seed, bool goOn)
{
	Players.resize(1);
	MyPlayerId = 0;
	MyPlayer = &Players[0];
	InspectPlayer = MyPlayer;
	SetRndSeed(seed);
	Check("network", NetworkMake());
	CreatePlayer(*MyPlayer, HeroClass::Warrior);
	CopyUtf8(MyPlayer->_pName, "Hero", sizeof(MyPlayer->_pName));
	MyPlayer->plractive = true;
	gbActivePlayers = 1;
	/* StartGame's: the hero's things were made with the sizes of the items' pictures, and those were given back. */
	InitCursor();
	NewCursor(CURSOR_HAND);

	Seeds = xoshiro128plusplus(seed);
	for (int i = 0; i < NUMLEVELS; i++) {
		DungeonSeeds[i] = Seeds.next();
		LevelSeeds[i] = std::nullopt;
	}
	giNumberOfLevels = 17;
	InitLevels();
	InitQuests();
	const bool kept = goOn && GameLoad();
	InitPortals();
	InitDungMsgs(*MyPlayer);
	ClearUniqueItemFlags();
	currlevel = kept ? 0 : PLAY_LEVEL;
	MyPlayer->setLevel(currlevel);
	MyPlayer->plractive = true;
	leveltype = GetLevelType(currlevel);
	/* SetupLocalPositions (multi.cpp): InitPlayer places a hero that begins in the dungeon, and one in the town is already there. */
	if (leveltype == DTYPE_TOWN) {
		MyPlayer->position.tile = { 75, 68 };
		MyPlayer->position.future = MyPlayer->position.tile;
	}
	gbProcessPlayers = true;
	ControlMode = ControlTypes::Gamepad;
}

void ActionStart(GameActionType type, void (*perform)())
{
	ControllerActionHeld = type;
	LastPlayerAction = PlayerActionType::None;
	perform();
}

void PanelToggle(GameActionType type)
{
	ControllerActionHeld = GameActionType_NONE;
	LastPlayerAction = PlayerActionType::None;
	ProcessGameAction(GameAction { type });
}

/* The spell that was ready before the one that is: a button changes one for the other. */
struct ReadySpell {
	SpellID spell = SpellID::Invalid;
	SpellType type = SpellType::Invalid;
	bool operator==(const ReadySpell &) const = default;
} ReadyNow, ReadyOther;

void ReadyWatch()
{
	const ReadySpell now = { MyPlayer->_pRSpell, MyPlayer->_pRSplType };

	if (!IsValidSpell(now.spell) || now == ReadyNow)
		return;
	if (IsValidSpell(ReadyNow.spell))
		ReadyOther = ReadyNow;
	ReadyNow = now;
}

/* Only if the hero still has it: a scroll may have been read, or a staff taken off. */
void ReadySwap()
{
	Player &player = *MyPlayer;
	uint64_t has = 0;

	if (!IsValidSpell(ReadyOther.spell))
		return;
	switch (ReadyOther.type) {
	case SpellType::Skill: has = player._pAblSpells; break;
	case SpellType::Spell: has = player._pMemSpells; break;
	case SpellType::Scroll: has = player._pScrlSpells; break;
	case SpellType::Charges: has = player._pISpells; break;
	default: break;
	}
	if ((has & GetSpellBitmask(ReadyOther.spell)) == 0)
		return;
	player._pRSpell = ReadyOther.spell;
	player._pRSplType = ReadyOther.type;
}

/* The one that is open closes, as the original does it for a pad: what the hand holds is put down first. False: there is no place for it, and
 * the inventory stays. */
bool SectionClose()
{
	if (invflag)
		PanelToggle(GameActionType_TOGGLE_INVENTORY);
	if (invflag)
		return false;
	if (SpellbookFlag)
		PanelToggle(GameActionType_TOGGLE_SPELL_BOOK);
	if (CharFlag)
		PanelToggle(GameActionType_TOGGLE_CHARACTER_INFO);
	if (QuestLogIsOpen)
		PanelToggle(GameActionType_TOGGLE_QUEST_LOG);
	return true;
}

/* The map was opened as a section, and closing it goes back to the game and not to the pause. */
bool MapAlone;

void SectionOpen(int section)
{
	static constexpr GameActionType Types[] = { GameActionType_TOGGLE_INVENTORY, GameActionType_TOGGLE_CHARACTER_INFO, GameActionType_TOGGLE_SPELL_BOOK,
		GameActionType_TOGGLE_QUEST_LOG };

	if (section == SectionNow() || !SectionClose())
		return;
	if (section != SectionMap) {
		PanelToggle(Types[section]);
		return;
	}
	PauseMode = 2;
	PauseChoice = PauseContinue;
	platform_pad_plain(true);
	MapAlone = true;
	StartAutomap();
}

int SectionBeside(int section, bool before)
{
	return (section + (before ? SectionCount - 1 : 1)) % SectionCount;
}

/* What opens and closes the windows, and what changes the ready spell. */
bool WindowToggle()
{
	const int section = SectionNow();
	const bool held = (PadHeld & PLATFORM_PAD_L) != 0;

	if (section >= 0) {
		if ((PadPressed & (PLATFORM_PAD_L | PLATFORM_PAD_R)) != 0)
			SectionOpen(SectionBeside(section, (PadPressed & PLATFORM_PAD_L) != 0));
		/* The character and the inventory are each a half of the window: what is put on is seen in the figures. */
		else if ((PadPressed & PLATFORM_PAD_Z) != 0 && CharFlag)
			PanelToggle(GameActionType_TOGGLE_INVENTORY);
		else if ((PadPressed & PLATFORM_PAD_Z) != 0 && section != SectionInventory)
			SectionOpen(SectionInventory);
		/* In the inventory B uses what the hand is on. */
		else if ((PadPressed & (section == SectionInventory ? PLATFORM_PAD_Z : PLATFORM_PAD_B)) != 0)
			SectionClose();
		else
			return false;
		return true;
	}
	if ((PadPressed & PLATFORM_PAD_Z) != 0)
		SectionOpen(held ? SectionQuests : SectionInventory);
	else if ((PadPressed & PLATFORM_PAD_R) != 0 && held)
		SectionOpen(SectionSpells);
	else if ((PadPressed & PLATFORM_PAD_R) != 0)
		ReadySwap();
	else if ((PadPressed & PLATFORM_PAD_C) != 0 && (held || SpellSelectFlag))
		PanelToggle(GameActionType_TOGGLE_QUICK_SPELL_MENU);
	else
		return false;
	return true;
}

void PauseEnd()
{
	PauseMode = 0;
	platform_pad_plain(false);
}

/* The map as a page of the pause's, where all of it can be looked at. Over the game that goes on it is MapOver's. */
void MapActions()
{
	constexpr unsigned TicksAStep = 3;
	static unsigned ticks;

	if ((PadPressed & (PLATFORM_PAD_A | PLATFORM_PAD_B | PLATFORM_PAD_C)) != 0) {
		AutomapActive = false;
		if (MapAlone)
			PauseEnd();
		return;
	}
	if ((PadPressed & (PLATFORM_PAD_L | PLATFORM_PAD_R)) != 0) {
		AutomapActive = false;
		PauseEnd();
		SectionOpen(SectionBeside(SectionMap, (PadPressed & PLATFORM_PAD_L) != 0));
		return;
	}
	ticks = PadPressed != 0 ? 0 : ticks + 1;
	if (ticks % TicksAStep != 0)
		return;
	if ((PadHeld & PLATFORM_PAD_UP) != 0)
		AutomapUp();
	if ((PadHeld & PLATFORM_PAD_DOWN) != 0)
		AutomapDown();
	if ((PadHeld & PLATFORM_PAD_LEFT) != 0)
		AutomapLeft();
	if ((PadHeld & PLATFORM_PAD_RIGHT) != 0)
		AutomapRight();
}

/* The pause: START goes on with the game from anywhere, its own buttons whatever the player has chosen for the game's. */
void PauseActions()
{
	bool over = (PadPressed & PLATFORM_PAD_START) != 0;
	int opens = -1;

	if (over) {
		options_close();
		AutomapActive = false;
	} else if (options_opened()) {
		options_press(PadPressed);
	} else if (AutomapActive) {
		MapActions();
	} else if ((PadPressed & (PLATFORM_PAD_UP | PLATFORM_PAD_DOWN)) != 0) {
		PauseChoice = static_cast<pause_choice>((PauseChoice + ((PadPressed & PLATFORM_PAD_UP) != 0 ? PauseCount - 1 : 1)) % PauseCount);
	} else if ((PadPressed & PLATFORM_PAD_B) != 0) {
		PauseChoice = PauseContinue;
	} else if ((PadPressed & (PLATFORM_PAD_A | PLATFORM_PAD_C)) != 0) {
		switch (PauseChoice) {
		case PauseContinue: over = true; break;
		case PauseOptions: options_open(); break;
		case PauseMap:
			MapAlone = false;
			StartAutomap();
			break;
		default: opens = PauseChoice - PauseSections; break;
		}
	}
	if (over || opens >= 0)
		PauseEnd();
	/* The game goes on with it open, as with the buttons that open it in the game. */
	if (opens >= 0)
		SectionOpen(opens);
}

/* InitPadmapActions (diablo.cpp), by the Saturn's buttons. */
void Actions()
{
	/* The one that is let go of ends what it began, whichever is held by then and whatever is open. */
	static constexpr uint32_t Buttons[] = { PLATFORM_PAD_A, PLATFORM_PAD_B, PLATFORM_PAD_C };
	static constexpr GameActionType Types[] = { GameActionType_PRIMARY_ACTION, GameActionType_SECONDARY_ACTION, GameActionType_CAST_SPELL };
	for (int i = 0; i < 3; i++) {
		if ((PadReleased & Buttons[i]) != 0 && ControllerActionHeld == Types[i]) {
			ControllerActionHeld = GameActionType_NONE;
			LastPlayerAction = PlayerActionType::None;
		}
	}
	if (MyPlayerIsDead) {
		/* The original loads the last saved game. There is none yet: the hero wakes up in the town, as in a game of many. */
		if ((PadPressed & PLATFORM_PAD_START) != 0)
			NetSendCmd(true, CMD_RETOWN);
		return;
	}
	if (PauseMode != 0) {
		PauseActions();
		return;
	}
	if ((PadPressed & PLATFORM_PAD_START) != 0 && (PadHeld & PLATFORM_PAD_L) != 0) {
		MapOver = !MapOver;
		return;
	}
	if ((PadPressed & PLATFORM_PAD_START) != 0) {
		PauseMode = 2;
		PauseChoice = PauseContinue;
		platform_pad_plain(true);
		GameSave();
		return;
	}
	if (qtextflag) {
		if ((PadPressed & (PLATFORM_PAD_A | PLATFORM_PAD_B | PLATFORM_PAD_C)) != 0) {
			qtextflag = false;
			stream_stop();
		}
		return;
	}
	if (IsPlayerInStore()) {
		if ((PadPressed & PLATFORM_PAD_A) != 0)
			StoreEnter();
		else if ((PadPressed & (PLATFORM_PAD_B | PLATFORM_PAD_C)) != 0)
			StoreESC();
		return;
	}

	if (WindowToggle())
		return;

	if ((PadPressed & PLATFORM_PAD_A) != 0)
		ActionStart(GameActionType_PRIMARY_ACTION, PerformPrimaryAction);
	else if ((PadPressed & PLATFORM_PAD_B) != 0)
		ActionStart(GameActionType_SECONDARY_ACTION, PerformSecondaryAction);
	else if ((PadPressed & PLATFORM_PAD_C) != 0)
		ActionStart(GameActionType_CAST_SPELL, PerformSpellAction);
	if ((PadPressed & PLATFORM_PAD_X) != 0)
		UseBeltItem(BeltItemType::Healing);
	if ((PadPressed & PLATFORM_PAD_Y) != 0)
		UseBeltItem(BeltItemType::Mana);
}

/* GameLogic (diablo.cpp), in its order. What the pad asks for is a message to oneself, and is read in the same tick. */
void Tick()
{
	ReadyWatch();
	Actions();
	if (PauseMode != 0) {
		/* The effect that is tried in the options, and the music. */
		sound_update();
		return;
	}
#ifdef DIABLO_UI
	/* The original's drawing closes it. */
	if (ui_qtext_done())
		qtextflag = false;
#endif
	plrctrls_every_frame();
	CheckCursMove();
	plrctrls_after_check_curs_move();
	RepeatPlayerAction();
	ProcessGameMessagePackets();
	ProcessPlayers();
	if (leveltype != DTYPE_TOWN) {
		ProcessMonsters();
		ProcessObjects();
		ProcessMissiles();
		ProcessItems();
		ProcessLightList();
		ProcessVisionList();
	} else {
		ProcessTowners();
		ProcessItems();
		ProcessMissiles();
	}
	sound_update();
	CheckTriggers();
	CheckQuests();
	plrctrls_after_game_logic();
	ClearLastSentPlayerCmd();
}

} // namespace

pause_choice PauseChoice;
bool MapOver;

int SectionNow()
{
	return AutomapActive ? SectionMap : invflag ? SectionInventory : SpellbookFlag ? SectionSpells : CharFlag ? SectionCharacter : QuestLogIsOpen ? SectionQuests : -1;
}

uint32_t SeedNext()
{
	return Seeds.next();
}

} // namespace devilution

void logic_run()
{
	using namespace devilution;

	HeadlessMode = true;
	gbIsSpawn = true;
	gbIsHellfire = false;
	gbIsMultiplayer = false;
	gbRunGame = true;
	TablesLoad();
	platform_tables_done();
#if defined(DIABLO_UI) && defined(__sh__)
	/* The game measures its items' names with the panel's letters. */
	ui_start(platform_ui());
#endif
	SoundsStart();

	/* The saved game's notices are in the language chosen. */
	options_load();
	const bool there = GameThere();
	const bool goOn = platform_title(there);
	const uint32_t seed = platform_seed();
	platform_say("seed %08lx, heap %lu\n", static_cast<unsigned long>(seed), static_cast<unsigned long>(platform_heap()));
	GameNew(seed, goOn);
	LevelEnter(WM_DIABNEWGAME);
	/* Every change of the pad is said with its tick, and a sum now and then: a PC given the same ones plays the same game. */
	for (uint32_t tick = 0;; tick++) {
		logic_wait();

		const uint32_t held = platform_pad(tick);
		PadPressed = held & ~PadHeld;
		PadReleased = PadHeld & ~held;
		if (held != PadHeld)
			platform_say("pad %lu %04lx\n", static_cast<unsigned long>(tick), static_cast<unsigned long>(held));
		PadHeld = held;
		platform_time_start();
		Tick();
		const uint32_t us = platform_time_us();
		TickSum += us;
		TickWorst = us > TickWorst ? us : TickWorst;
		logic_ticks += 50;
		if (tick % SumTicks == SumTicks - 1) {
			platform_say("sum %lu %08lx level %d at %d,%d life %d; tick %lu worst %lu\n", static_cast<unsigned long>(tick + 1), static_cast<unsigned long>(Sum()), currlevel,
			    MyPlayer->position.tile.x, MyPlayer->position.tile.y, MyPlayer->_pHitPoints.raw(), static_cast<unsigned long>(TickSum / SumTicks),
			    static_cast<unsigned long>(TickWorst));
			TickSum = TickWorst = 0;
		}
		if (logic_event >= 0) {
			const interface_mode mode = static_cast<interface_mode>(logic_event);
			logic_event = -1;
			LevelEnter(mode);
		}
	}
}
