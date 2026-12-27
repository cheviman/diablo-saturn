/**
 *    Name:         main.cpp
 *    Description:  A level of DevilutionX's own logic, with no picture and no sound: made by its generator, with 100 monsters, 20 of
 *                  them around the hero, and played by itself, with what each part of a tick costs and a sum of the monsters' state after so many. The
 *                  same sums on a PC and on the SH-2 say that both ran the same game.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdint>
#include <cstdlib>
#include <string_view>

#include "automap.h"
#include "dead.h"
#include "diablo.h"
#include "engine/path.h"
#include "engine/render/text_render.hpp"
#include "engine/random.hpp"
#include "game_mode.hpp"
#include "headless_mode.hpp"
#include "inv.h"
#include "items.h"
#include "engine/light_tables.hpp"
#include "engine/load_file.hpp"
#include "levels/drlg_l1.h"
#include "levels/gendung.h"
#include "levels/themes.h"
#include "levels/tile_properties.hpp"
#include "levels/trigs.h"
#include "lighting.h"
#include "missiles.h"
#include "monster.h"
#include "msg.h"
#include "multi.h"
#include "objects.h"
#include "options.h"
#include "player.h"
#include "qol/chatlog.h"
#include "quests.h"
#include "spells.h"
#include "stores.h"
#include "storm/storm_net.hpp"
#include "tables/misdat.h"
#include "tables/monstdat.h"
#include "tables/objdat.h"
#include "tables/playerdat.hpp"
#include "tables/questdat.hpp"
#include "tables/shrinedat.hpp"
#include "tables/spelldat.h"
#include "tables/textdat.h"

#include "utils/utf8.hpp"

#include "base.h"
#include "platform.h"

namespace devilution {

/* There is no place to save. */
bool FileExists(const char *) { return false; }

namespace {

constexpr uint32_t Seed = 0x1234567;
constexpr int Level = 4;	/* the shareware's last; the deeper ones' files aren't in it */
constexpr unsigned MostTicks = 200;
constexpr unsigned SumTicks = 40;
constexpr size_t LevelMonsters = 80;	/* the most the level keeps of its own */
constexpr size_t AroundMonsters = 20;
constexpr int AroundTiles = 6;

enum { PartMessages, PartPlayers, PartMonsters, PartObjects, PartMissiles, PartItems, PartLight, PartVision, PartRest, Parts };
const char *const PartNames[Parts] = { "messages", "players", "monsters", "objects", "missiles", "items", "light", "vision", "rest" };

uint32_t Sums[Parts], Worsts[Parts], TotalSum, TotalWorst;
uint32_t Chance;	/* this file's own, so that the game's isn't moved */

uint32_t Next(uint32_t limit)
{
	Chance = Chance * 1103515245 + 12345;
	return ((Chance >> 16) & 0x7FFF) % limit;
}

/* LoadGameLevel (diablo.cpp) for a dungeon entered the first time, without what is for the screen, the sound and the network. */
void LevelMake()
{
	for (uint32_t &seed : DungeonSeeds)
		seed = Seed;
	currlevel = Level;
	leveltype = GetLevelType(currlevel);
	setlevel = false;
	InitQuests();
	MyPlayer->setLevel(currlevel);

	SetRndSeed(Seed);
	MakeLightTable();
	Check("sol", LoadLevelSOLData());
	pMegaTiles = nullptr;
	{
		auto tiles = LoadFileInMemWithStatus<MegaTile>("levels\\l1data\\l1.til");
		if (!tiles.has_value())
			app_fatal(tiles.error());
		pMegaTiles = std::move(*tiles);
	}
	SetRndSeed(Seed);
	InitLighting();
	InitLevelMonsters();
	CreateDungeon(Seed, ENTRY_MAIN);
	InitL1Triggers();
	Freeupstairs();
	SetRndSeed(Seed);
	Check("types", GetLevelMTypes());
	logic_kinds_ready();
	InitThemes();
	InitPlayer(*MyPlayer, true);
	SetRndSeed(Seed);
	HoldThemeRooms();
	InitGolems();
	InitObjects();
	Check("monsters", InitMonsters());
	InitItems();
	CreateThemeRooms();
	InitMissiles();
	InitCorpses();
	SavePreLighting();
	SyncInitPlrPos(*MyPlayer);
	StartStand(*MyPlayer, Direction::South);
	/* UpdateMonsterLights is diablo.cpp's own, and only for monsters that carry a light: none in the shareware's. */
	memcpy(dLight, dPreLight, sizeof(dLight));
	ChangeLightXY(MyPlayer->lightId, MyPlayer->position.tile);
	ProcessLightList();
	ProcessVisionList();
	MarkWalkabilityChanged();
}

bool PlaceGet(Point *place, int near)
{
	for (unsigned tries = 0; tries < 4000; tries++) {
		Point at { 16 + static_cast<int>(Next(DMAXX * 2)), 16 + static_cast<int>(Next(DMAXY * 2)) };
		if (near != 0) {
			at.x = MyPlayer->position.tile.x - near + static_cast<int>(Next(near * 2 + 1));
			at.y = MyPlayer->position.tile.y - near + static_cast<int>(Next(near * 2 + 1));
			if (!InDungeonBounds(at))
				continue;
		}
		if (dMonster[at.x][at.y] == 0 && dPlayer[at.x][at.y] == 0 && !IsTileSolid(at) && dObject[at.x][at.y] == 0
		    && dPiece[at.x][at.y] != 0 && dTransVal[at.x][at.y] != 0) {
			*place = at;
			return true;
		}
	}
	return false;
}

/* The ones around the hero. */
void MonstersFill()
{
	Point place;
	const size_t before = ActiveMonsterCount;

	while (ActiveMonsterCount < before + AroundMonsters && PlaceGet(&place, AroundTiles)) {
		/* One at a time: a call's arguments are worked out in the order each compiler likes. */
		const Direction direction = static_cast<Direction>(Next(8));
		const size_t kind = Next(static_cast<uint32_t>(LevelMonsterTypeCount));
		if (AddMonster(place, direction, kind, true) == nullptr)
			break;
	}
	platform_say("monsters: %u before, %u now, %u kinds\n", static_cast<unsigned>(before), static_cast<unsigned>(ActiveMonsterCount),
	    static_cast<unsigned>(LevelMonsterTypeCount));
}

template <typename F>
uint32_t Part(int which, F &&run)
{
	platform_time_start();
	run();
	const uint32_t us = platform_time_us();
	Sums[which] += us;
	Worsts[which] = us > Worsts[which] ? us : Worsts[which];
	return us;
}

/* GameLogic (diablo.cpp), in its order. */
uint32_t Tick()
{
	/* A door that a monster opens is a message to oneself: the single player's game has a network too. */
	uint32_t us = Part(PartMessages, ProcessGameMessagePackets);
	us += Part(PartPlayers, ProcessPlayers);
	us += Part(PartMonsters, ProcessMonsters);
	us += Part(PartObjects, ProcessObjects);
	us += Part(PartMissiles, ProcessMissiles);
	us += Part(PartItems, ProcessItems);
	us += Part(PartLight, ProcessLightList);
	us += Part(PartVision, ProcessVisionList);
	us += Part(PartRest, [] {
		CheckTriggers();
		CheckQuests();
	});
	logic_ticks += 50;
	return us;
}

void Play(const char *name, bool awake, unsigned Ticks)
{
	uint32_t slow = 0, paths = 0, steps = 0;
	Point last = MyPlayer->position.tile;

	for (int i = 0; i < Parts; i++)
		Sums[i] = Worsts[i] = 0;
	TotalSum = TotalWorst = 0;
	logic_scene_start();
	for (unsigned tick = 0; tick < Ticks; tick++) {
		logic_wait();
		/* The hero lives through it all, and always has somewhere to go. */
		MyPlayer->_pHitPoints = MyPlayer->_pMaxHP;
		MyPlayer->_pHPBase = MyPlayer->_pMaxHPBase;
		if (MyPlayer->_pmode == PM_STAND && MyPlayer->walkpath[0] == WALK_NONE) {
			Point place;
			if (PlaceGet(&place, 10))
				MakePlrPath(*MyPlayer, place, true);
			paths += MyPlayer->walkpath[0] != WALK_NONE ? 1 : 0;
		}
		if (awake)
			for (size_t i = 0; i < ActiveMonsterCount; i++)
				Monsters[ActiveMonsters[i]].activeForTicks = UINT8_MAX;

		const uint32_t us = Tick();
		steps += MyPlayer->position.tile != last ? 1 : 0;
		last = MyPlayer->position.tile;
		TotalSum += us;
		TotalWorst = us > TotalWorst ? us : TotalWorst;
		slow += us > 25000 ? 1 : 0;
		if (us > 50000)
			platform_say("  %s, tick %u: %lu us, %lu us into the scene\n", name, tick, static_cast<unsigned long>(us), static_cast<unsigned long>(TotalSum));
		if ((tick % SumTicks) == SumTicks - 1)
			platform_say("sum %s %u %08lx\n", name, tick + 1, static_cast<unsigned long>(Sum()));
	}
	platform_say("%s: tick mean %lu us, worst %lu us, over 25 ms %lu of %u\n", name, static_cast<unsigned long>(TotalSum / Ticks),
	    static_cast<unsigned long>(TotalWorst), static_cast<unsigned long>(slow), Ticks);
	platform_say("  the hero: %lu paths, %lu tiles\n", static_cast<unsigned long>(paths), static_cast<unsigned long>(steps));
	for (int i = 0; i < Parts; i++)
		platform_say("  %s: mean %lu us, worst %lu us\n", PartNames[i], static_cast<unsigned long>(Sums[i] / Ticks), static_cast<unsigned long>(Worsts[i]));
	logic_scene_end();
}

} // namespace
} // namespace devilution

void logic_run()
{
	using namespace devilution;

	HeadlessMode = true;
	gbIsSpawn = true;
	gbIsHellfire = false;
	gbIsMultiplayer = false;
	gbRunGame = true;
	Chance = 1;
	platform_say("sizes: monster %u, player %u, item %u, object %u, missile %u\n", static_cast<unsigned>(sizeof(Monster)),
	    static_cast<unsigned>(sizeof(Player)), static_cast<unsigned>(sizeof(Item)), static_cast<unsigned>(sizeof(Object)),
	    static_cast<unsigned>(sizeof(Missile)));
	platform_time_start();
	TablesLoad();
	platform_say("tables: %lu us, heap %lu\n", static_cast<unsigned long>(platform_time_us()), static_cast<unsigned long>(platform_heap()));
	Players.resize(1);
	MyPlayerId = 0;
	MyPlayer = &Players[0];
	InspectPlayer = MyPlayer;
	SetRndSeed(Seed);
	CreatePlayer(*MyPlayer, HeroClass::Warrior);
	CopyUtf8(MyPlayer->_pName, "Hero", sizeof(MyPlayer->_pName));
	MyPlayer->plractive = true;
	Check("network", NetworkMake());
	platform_time_start();
	LevelMake();
	platform_say("level: %lu us, heap %lu\n", static_cast<unsigned long>(platform_time_us()), static_cast<unsigned long>(platform_heap()));
	platform_say("the hero: tile %d,%d mode %d active %d level %d-%d walk frames %d, solid %d\n", MyPlayer->position.tile.x, MyPlayer->position.tile.y,
	    static_cast<int>(MyPlayer->_pmode), MyPlayer->plractive ? 1 : 0, MyPlayer->plrlevel, MyPlayer->isOnActiveLevel() ? 1 : 0, MyPlayer->_pWFrames,
	    IsTileSolid(MyPlayer->position.tile) ? 1 : 0);
	platform_say("sum level 0 %08lx\n", static_cast<unsigned long>(Sum()));
	MonstersCut(LevelMonsters);
	logic_level_ready();
	Play("as-made", false, MostTicks);
	MonstersFill();
	Play("100", false, MostTicks);
	Play("all-awake", true, SumTicks);
	platform_say("heap %lu\nEND\n", static_cast<unsigned long>(platform_heap()));
}
