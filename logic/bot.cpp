/**
 *    Name:         bot.cpp
 *    Description:  A player for the checks, on the PC only: it holds the pad's buttons as somebody who goes down to the second level, the shareware's last,
 *                  and back to the town, hits what is in its way, opens the doors in its way and picks up what lies beside it. What it presses goes to
 *                  the disc with tools/pads.py. It reads the game's state and changes nothing of it.
 *                  With HUNT=1 it stays on its level, goes after the monsters, archers first, and after what they leave, and says when there
 *                  is something of that to look at.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "cursor.h"
#include "items.h"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "levels/trigs.h"
#include "minitext.h"
#include "missiles.h"
#include "monster.h"
#include "objects.h"
#include "player.h"
#include "stores.h"

#include "platform.h"

using namespace devilution;

namespace {

bool Down = true;	/* which way it goes */
Point Last;
uint32_t Still;		/* ticks on one tile */
uint32_t Fight;		/* until when it goes on hitting: it runs from the ones that aren't in its way */
uint32_t Random = 12345;

/* The pad's directions by a step's x and y, -1 to 1 each. */
uint32_t Buttons(int x, int y)
{
	static constexpr uint32_t U = PLATFORM_PAD_UP, D = PLATFORM_PAD_DOWN, L = PLATFORM_PAD_LEFT, R = PLATFORM_PAD_RIGHT;
	static constexpr uint32_t By[3][3] = { { U, U | L, L }, { U | R, 0, D | L }, { R, D | R, D } };
	return By[x + 1][y + 1];
}

bool Passes(Point p)
{
	if (!InDungeonBounds(p))
		return false;
	const Object *object = FindObjectAtPosition(p);
	return (object != nullptr && object->isDoor()) || (!IsTileSolid(p) && !IsTileOccupied(p)) || dPlayer[p.x][p.y] != 0;
}

/* The first step of the shortest way to a tile. */
Displacement Way(Point from, Point to)
{
	static constexpr int8_t Steps[8][2] = { { 1, 0 }, { 0, 1 }, { -1, 0 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 } };
	std::vector<int16_t> back(MAXDUNX * MAXDUNY, -1);
	std::vector<Point> queue { to };

	back[to.x * MAXDUNY + to.y] = 8;
	for (size_t i = 0; i < queue.size(); i++) {
		const Point at = queue[i];
		if (at == from) {
			const int step = back[at.x * MAXDUNY + at.y];
			return step == 8 ? Displacement {} : Displacement { -Steps[step][0], -Steps[step][1] };
		}
		for (int step = 0; step < 8; step++) {
			const Point next = at + Displacement { Steps[step][0], Steps[step][1] };
			if (!Passes(next) || back[next.x * MAXDUNY + next.y] >= 0)
				continue;
			if (step >= 4 && (!Passes({ at.x, next.y }) || !Passes({ next.x, at.y }) || dObject[at.x][at.y] != 0 || dObject[next.x][next.y] != 0))
				continue;
			back[next.x * MAXDUNY + next.y] = static_cast<int16_t>(step);
			queue.push_back(next);
		}
	}
	return {};
}

/* Where to, the hunting one: what lies within 8 steps, and the nearest monster, an archer as if it was 12 steps nearer. */
Point Prey(Point here)
{
	Point best = here;
	int nearest = 1000;

	for (uint8_t i = 0; i < ActiveItemCount; i++) {
		const Point at = Items[ActiveItems[i]].position;
		if (here.WalkingDistance(at) <= 8 && Way(here, at) != Displacement {} && here.WalkingDistance(at) < nearest) {
			nearest = here.WalkingDistance(at);
			best = at;
		}
	}
	if (nearest != 1000)
		return best;
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		const Monster &monster = Monsters[ActiveMonsters[i]];
		const Point at = monster.position.tile;
		const int far = here.WalkingDistance(at) - (monster.type().type == MT_WSKELBW || monster.type().type == MT_TSKELBW ? 12 : 0);
		if (monster.hitPoints.raw() >> 6 > 0 && monster.isPossibleToHit() && far < nearest && Way(here, at) != Displacement {}) {
			nearest = far;
			best = at;
		}
	}
	return best;
}

/* What there is to look at now, when it is another thing than before. */
void Tell(uint32_t tick, Point here)
{
	static int items, missiles, dead, life;
	int lying = 0, alive = 0;

	for (uint8_t i = 0; i < ActiveItemCount; i++)
		lying += here.WalkingDistance(Items[ActiveItems[i]].position) <= 5 ? 1 : 0;
	for (size_t i = 0; i < ActiveMonsterCount; i++)
		alive += Monsters[ActiveMonsters[i]].hitPoints.raw() >> 6 > 0 ? 1 : 0;
	const int flying = static_cast<int>(Missiles.size()), hurt = MyPlayer->_pHitPoints.raw() >> 6;
	if (lying != items || flying != missiles || alive != dead || hurt != life)
		platform_say("see %lu: at %d,%d items %d missiles %d monsters %d life %d gold %d\n", static_cast<unsigned long>(tick), here.x, here.y, lying, flying,
		    alive, hurt, MyPlayer->_pGold);
	items = lying;
	missiles = flying;
	dead = alive;
	life = hurt;
}

} // namespace

uint32_t bot_pad(uint32_t tick)
{
	const Player &me = *MyPlayer;
	const Point here = me.position.tile;
	const bool on = tick % 4 < 2;	/* a button that is pressed again and again */

	Still = here == Last ? Still + 1 : 0;
	Last = here;
	if (MyPlayerIsDead)
		return on ? PLATFORM_PAD_START : 0;
	if (IsPlayerInStore() || qtextflag)
		return on ? PLATFORM_PAD_B : 0;
	if (me._pHitPoints.raw() * 5 < me._pMaxHP.raw() * 2 && tick % 16 < 2)
		return PLATFORM_PAD_X;
	static const bool hunt = std::getenv("HUNT") != nullptr;
	if (hunt)
		Tell(tick, here);
	if (currlevel == 0)
		Down = true;
	else if (currlevel == 2)
		Down = false;
	if (leveltype != DTYPE_TOWN && (Still > 4 || tick < Fight)) {
		for (size_t i = 0; i < ActiveMonsterCount; i++) {
			const Monster &monster = Monsters[ActiveMonsters[i]];
			if (monster.hitPoints.raw() >> 6 > 0 && monster.isPossibleToHit() && here.WalkingDistance(monster.position.tile) <= 1 && Still < 200) {
				Fight = tick + 10;
				return PLATFORM_PAD_A;
			}
		}
	}
	if (pcursitem != -1 && Still < 40)
		return on ? PLATFORM_PAD_B : 0;
	if (Still > 30 && tick % 32 < 12) {
		if (tick % 32 == 0)
			Random = Random * 1103515245 + 12345;
		return Buttons(static_cast<int>(Random >> 16) % 3 - 1, static_cast<int>(Random >> 20) % 3 - 1) | (Still > 60 && on ? PLATFORM_PAD_A : 0);
	}
	if (Still == 30)
		platform_say("bot: %lu: at %d,%d, monster %d, object %d, item %d, mode %d, triggers %d, the first %d,%d is %d\n", static_cast<unsigned long>(tick), here.x, here.y,
		    pcursmonst, ObjectUnderCursor != nullptr ? static_cast<int>(ObjectUnderCursor->_otype) : -1, pcursitem, static_cast<int>(me._pmode), numtrigs,
		    trigs[0].position.x, trigs[0].position.y, static_cast<int>(trigs[0]._tmsg));
	if (hunt) {
		const Displacement step = Way(here, Prey(here));
		const Object *object = FindObjectAtPosition(here + step);
		if (object != nullptr && object->isDoor() && IsTileSolid(here + step) && Still >= 4)
			return on ? PLATFORM_PAD_A : 0;
		return step == Displacement {} ? 0 : Buttons(step.deltaX, step.deltaY);
	}
	for (int i = 0; i < numtrigs; i++) {
		if (trigs[i]._tmsg != (Down ? WM_DIABNEXTLVL : WM_DIABPREVLVL))
			continue;
		/* A direction that is held is walked one tile further than it was meant to: near the stairs it goes step by step. */
		if (here.WalkingDistance(trigs[i].position) <= 3 && me._pmode != PM_STAND)
			return 0;
		const Displacement step = Way(here, trigs[i].position);
		const Point next = here + step;
		if (step == Displacement {})
			continue;
		const Object *object = FindObjectAtPosition(next);
		if (object != nullptr && object->isDoor() && IsTileSolid(next))
			return Still < 4 ? Buttons(step.deltaX, step.deltaY) : on ? PLATFORM_PAD_A : 0;
		return Buttons(step.deltaX, step.deltaY);
	}
	return 0;
}
