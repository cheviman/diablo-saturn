/**
 *    Name:         pcstats.cpp
 *    Description:  The PC's logic_*: with STATS set, each level's pieces, objects and kinds in one line each, from which the room its art
 *                  takes is worked out (tools/room.py).
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdio>
#include <cstdlib>
#include <set>

#include "levels/gendung.h"
#include "monster.h"
#include "levels/tile_properties.hpp"
#include "objects.h"
#include "player.h"
#include "tables/monstdat.h"
#include "tables/objdat.h"

#include "platform.h"

using namespace devilution;

void logic_kinds_ready(void) {}
void logic_scene_start(void) {}
void logic_wait(void) {}
void logic_scene_end(void) {}
void logic_level_leave(int) {}
void logic_level_ready(void)
{
	/* Where one can walk, a line for each x: # not, a digit where somebody stands. */
	if (std::getenv("MAP") != nullptr)
		for (int x = 16; x < 96; x++) {
			std::printf("map %2d ", x);
			for (int y = 16; y < 96; y++)
				std::putchar(MyPlayer->position.tile == Point { x, y } ? '@' : dMonster[x][y] != 0 ? '0' + dMonster[x][y] % 75 : TileHasAny({ x, y }, TileProperties::Solid) ? '#' : '.');
			std::putchar('\n');
		}
	if (std::getenv("STATS") == nullptr)
		return;

	std::set<int> pieces, specials, objects;
	std::set<std::string> kinds;
	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++) {
			pieces.insert(dPiece[x][y]);
			specials.insert(dSpecial[x][y]);
		}
	for (int i = 0; i < ActiveObjectCount; i++)
		objects.insert(AllObjects[Objects[ActiveObjects[i]]._otype].ofindex);
	for (size_t i = 0; i < LevelMonsterTypeCount; i++)
		kinds.insert(LevelMonsterTypes[i].data().spritePath());
	std::printf("stat level %d pieces", currlevel);
	for (int one : pieces) std::printf(" %d", one);
	std::printf("\nstat level %d objects", currlevel);
	for (int one : objects) std::printf(" %s", ObjMasterLoadList[one].c_str());
	std::printf("\nstat level %d kinds", currlevel);
	for (const std::string &one : kinds) std::printf(" %s", one.c_str());
	std::printf("\n");
}
