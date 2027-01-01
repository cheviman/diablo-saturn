/**
 *    Name:         talk.cpp
 *    Description:  Everybody in town can be talked to with the pad alone, with A and with B, from each tile up to four steps away, as a game begins
 *                  and on coming back from the dungeon (tests/play/talk.sh). It takes logic/bot.cpp's place.
 *    Version:      0.1.0
 *    Created:      01-01-2027
 *    Author:       Sebastian Toyos
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "controls/plrctrls.h"
#include "cursor.h"
#include "interfac.h"
#include "levels/gendung.h"
#include "minitext.h"
#include "monster.h"
#include "player.h"
#include "stores.h"
#include "towners.h"

#include "platform.h"

using namespace devilution;

namespace {

constexpr int Reach = 4, Rounds = 4;

int Bad, Talked, Others, Far, Round;
int Seen;
size_t Who, From;
uint32_t Ticks;
std::vector<Point> Places;

enum { Begin, Stand, Press, Wait, Close, Closing, Travel, Back } Now = Begin;

void HeroPut(Point at)
{
	Player &me = *MyPlayer;
	for (auto &column : dPlayer)
		for (auto &one : column)
			one = 0;
	me.position.tile = me.position.future = me.position.old = at;
	me.walkpath[0] = WALK_NONE;
	me.destAction = ACTION_NONE;
	StartStand(me, GetDirection(at, Towners[Who].position));
	me.occupyTile(at, false);
}

void PlacesFind(const Towner &towner)
{
	Places.clear();
	for (int x = -Reach; x <= Reach; x++)
		for (int y = -Reach; y <= Reach; y++) {
			const Point at = towner.position + Displacement { x, y };
			if ((x != 0 || y != 0) && InDungeonBounds(at) && PosOkPlayer(*MyPlayer, at))
				Places.push_back(at);
		}
}

bool Next()
{
	From++;
	while (From >= Places.size()) {
		Who++;
		From = 0;
		while (Who < Towners.size() && Towners[Who]._ttype == TOWN_COW)
			Who++;
		if (Who >= Towners.size())
			return false;
		PlacesFind(Towners[Who]);
		if (Places.empty()) {
			std::printf("FAILED round %d %s has no tile beside\n", Round, Towners[Who].name.data());
			Bad++;
		}
	}
	return true;
}

void First()
{
	Who = 0;
	From = 0;
	while (Towners[Who]._ttype == TOWN_COW)
		Who++;
	PlacesFind(Towners[Who]);
}

} // namespace

uint32_t bot_pad(uint32_t)
{
	Ticks++;
	switch (Now) {
	case Begin:
		if (leveltype != DTYPE_TOWN || Ticks < 5)
			return 0;
		std::printf("round %d: %zu in town\n", Round, Towners.size());
		First();
		HeroPut(Places[0]);
		Now = Stand;
		Ticks = 0;
		return 0;
	case Stand:
		if (Ticks < 3)
			return 0;
		Seen = pcursmonst;
		Now = Press;
		Ticks = 0;
		return Round % 2 == 0 ? PLATFORM_PAD_A : PLATFORM_PAD_B;
	case Press:
		if (Ticks < 3)
			return Round % 2 == 0 ? PLATFORM_PAD_A : PLATFORM_PAD_B;
		Now = Wait;
		Ticks = 0;
		return 0;
	case Wait:
		if (IsPlayerInStore() || qtextflag) {
			Talked++;
			/* Somebody else the same way, and nearer. */
			Others += Seen != static_cast<int>(Who);
		} else if (Ticks < 100) {
			return 0;
		} else {
			const Point at = Places[From], is = Towners[Who].position;
			std::printf("FAILED round %d %s from %d,%d at %d,%d: target %d, %d steps\n", Round, Towners[Who].name.data(), at.x - is.x, at.y - is.y, is.x, is.y, Seen, at.WalkingDistance(is));
			/* From further the way round a wall or a fence may be longer than the hero goes: Farnham's and Wirt's have two such tiles. */
			Bad += at.WalkingDistance(is) <= 1;
			Far++;
		}
		Now = Close;
		Ticks = 0;
		return 0;
	case Close:
		ActiveStore = TalkID::None;
		qtextflag = false;
		if (Next()) {
			HeroPut(Places[From]);
			Now = Stand;
		} else if (Round < Rounds - 1) {
			Round++;
			StartNewLvl(*MyPlayer, WM_DIABNEXTLVL, 1);
			Now = Travel;
		} else {
			std::printf("%d talks, %d with another, %d too far round\n%s\n", Talked, Others, Far, Bad == 0 ? "PASSED" : "BAD");
			std::fflush(stdout);
			std::_Exit(Bad == 0 ? 0 : 1);
		}
		Ticks = 0;
		return 0;
	case Travel:
		if (leveltype == DTYPE_TOWN || Ticks < 40)
			return 0;
		StartNewLvl(*MyPlayer, WM_DIABPREVLVL, 0);
		Now = Begin;
		Ticks = 0;
		return 0;
	default:
		return 0;
	}
}
