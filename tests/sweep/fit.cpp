/**
 *    Name:         fit.cpp
 *    Description:  The sweep's levels: for one seed after another, the town and both of the shareware's levels are made as the disc makes
 *                  them, and each says what its art takes (tools/room.py) and how near it is to the lists' ends. Built by tests/sweep/sweep.sh
 *                  in place of logic/play.cpp, which is included here for its LevelEnter. Each seed is played by a fork of its own, so that
 *                  none leaves anything to the next.
 *    Version:      0.1.0
 *    Created:      31-12-2026
 *    Author:       Sebastian Toyos
 *
 *    FIT_SEEDS=<first>:<count> (indices of the sweep's seeds, not the seeds themselves; 0:100 by itself).
 *    FIT_SEED=<hex> plays that one seed only.
 *    FIT_USE=1 also uses everything on each level, comes back to it and uses the doors again: `grew` says a piece that wasn't kept.
 */
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <sys/wait.h>
#include <unistd.h>

#define logic_run play_logic_run
#include "../../logic/play.cpp"
#undef logic_run

extern "C" void logic_run(void);

namespace devilution {
namespace {

/* A seed of the sweep by its number: splitmix32's mix, so that neighbours are far apart, as two games' seeds (the console's clock) are
 * not. */
uint32_t SweepSeed(uint32_t index)
{
	uint32_t z = index * 0x9E3779B9u + 0x9E3779B9u;

	z = (z ^ (z >> 16)) * 0x85EBCA6Bu;
	z = (z ^ (z >> 13)) * 0xC2B2AE35u;
	return z ^ (z >> 16);
}

/* What the level asks of the cartridge and of the lists. */
void LevelSay(uint32_t seed)
{
	std::set<int> pieces, objects;
	std::set<std::string> kinds;
	std::set<int> objectNames;
	int uniques = 0;

	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++)
			pieces.insert(dPiece[x][y]);
	if (leveltype != DTYPE_TOWN) {
		for (int i = 0; i < ActiveObjectCount; i++)
			objects.insert(AllObjects[Objects[ActiveObjects[i]]._otype].ofindex);
		for (size_t i = 0; i < LevelMonsterTypeCount; i++)
			if (LevelMonsterTypes[i].type != MT_GOLEM)
				kinds.insert(LevelMonsterTypes[i].data().spritePath());
		for (size_t i = 0; i < ActiveMonsterCount; i++)
			uniques += Monsters[ActiveMonsters[i]].isUnique() ? 1 : 0;
	}
	std::printf("stat %08x level %d pieces", seed, currlevel);
	for (int one : pieces)
		std::printf(" %d", one);
	std::printf("\nstat %08x level %d objects", seed, currlevel);
	for (int one : objects)
		std::printf(" %s", ObjMasterLoadList[one].c_str());
	std::printf("\nstat %08x level %d kinds", seed, currlevel);
	for (const std::string &one : kinds)
		std::printf(" %s", one.c_str());
	std::printf("\nstat %08x level %d counts types=%zu monsters=%zu uniques=%d objects=%d items=%d lights=%d missiles=%zu heap=%u store=%zu\n",
	    seed, currlevel, static_cast<size_t>(LevelMonsterTypeCount), static_cast<size_t>(ActiveMonsterCount), uniques,
	    leveltype == DTYPE_TOWN ? 0 : ActiveObjectCount, static_cast<int>(ActiveItemCount), ActiveLightCount, Missiles.size(),
	    static_cast<unsigned>(platform_heap()), StoreUsed());
}

constexpr int DoorFirst = 391, DoorEnd = 412;	/* game/scene.cpp: DoorPieces to DoorPiecesEnd */

std::set<int> Pieces()
{
	std::set<int> pieces;
	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++)
			pieces.insert(dPiece[x][y]);
	return pieces;
}

/* The pieces the disc keeps the tiles of when this level is loaded as it is: the map's with the doors closed (game/scene.cpp's
 * logic_level_ready), or without that, for the control. */
std::set<int> PiecesKept(bool closing)
{
	std::vector<std::pair<uint16_t *, uint16_t>> was;
	for (int i = 0; closing && i < ActiveObjectCount; i++) {
		const Object &door = Objects[ActiveObjects[i]];
		if (door._otype != OBJ_L1LDOOR && door._otype != OBJ_L1RDOOR)
			continue;
		const Point beside = door.position + (door._otype == OBJ_L1LDOOR ? Direction::NorthEast : Direction::NorthWest);
		for (const auto &[at, closed] : { std::pair { door.position, door._oVar1 }, std::pair { beside, door._oVar2 } }) {
			was.emplace_back(&dPiece[at.x][at.y], dPiece[at.x][at.y]);
			dPiece[at.x][at.y] = closed - 1;
		}
	}
	const std::set<int> kept = Pieces();
	for (size_t i = was.size(); i-- != 0;)
		*was[i].first = was[i].second;
	return kept;
}

/* Says what the map shows that wasn't kept. */
void PiecesCheck(uint32_t seed, const char *when, const std::set<int> &kept)
{
	for (int one : Pieces())
		if (kept.count(one) == 0 && (one < DoorFirst || one >= DoorEnd))
			std::printf("grew %08x level %d %s piece %d\n", seed, currlevel, when, one);
}

/* Everything that can be done to the level's things: doors opened or closed, barrels and crosses broken, the rest operated. */
void ThingsUse(bool doorsOnly)
{
	const std::vector<int> all(ActiveObjects, ActiveObjects + ActiveObjectCount);
	for (int i : all) {
		Object &object = Objects[i];
		if (object.isDoor())
			OperateObject(*MyPlayer, object);
		else if (doorsOnly)
			continue;
		else if (object.IsBarrel() || object.IsCrux())
			BreakObject(*MyPlayer, object);
		else
			OperateObject(*MyPlayer, object);
	}
}

/* A level used, left, come back to and used again shows no piece that its tiles weren't kept for. The first time the tiles are the made
 * level's; the next, those of the level as it was left, which have to be among the first's, so that tools/room.py's sum of the first
 * holds. */
void LevelUse(uint32_t seed)
{
	const std::set<int> made = PiecesKept(true);
	ThingsUse(false);
	PiecesCheck(seed, "used", made);
	const int level = currlevel;
	MyPlayer->setLevel(level - 1);
	LevelEnter(WM_DIABPREVLVL);
	MyPlayer->setLevel(level);
	LevelEnter(WM_DIABNEXTLVL);
	const std::set<int> kept = PiecesKept(true), without = PiecesKept(false);
	for (int one : kept)
		if (made.count(one) == 0 && (one < DoorFirst || one >= DoorEnd))
			std::printf("grew %08x level %d kept-again piece %d\n", seed, currlevel, one);
	PiecesCheck(seed, "come-back", kept);
	ThingsUse(true);
	PiecesCheck(seed, "doors-again", kept);
	/* The control: what the same doing shows that the disc, without closing the doors, wouldn't have kept. */
	int lost = 0;
	for (int one : Pieces())
		lost += without.count(one) == 0 && (one < DoorFirst || one >= DoorEnd) ? 1 : 0;
	if (lost != 0)
		std::printf("control %08x level %d: %d pieces\n", seed, currlevel, lost);
}

void SeedPlay(uint32_t seed)
{
	GameNew(seed, false);
	LevelEnter(WM_DIABNEWGAME);
	LevelSay(seed);
	/* Down the stairs, as the trigger does it: CMD_NEWLVL sets the player's level and the mode. */
	for (int level = 1; level <= 2; level++) {
		MyPlayer->setLevel(level);
		LevelEnter(WM_DIABNEXTLVL);
		LevelSay(seed);
		if (std::getenv("FIT_USE") != nullptr)
			LevelUse(seed);
	}
	/* And back up, so that the store holds all three. */
	MyPlayer->setLevel(1);
	LevelEnter(WM_DIABPREVLVL);
	MyPlayer->setLevel(0);
	LevelEnter(WM_DIABPREVLVL);
	std::printf("stat %08x level 0 kept store=%zu\n", seed, StoreUsed());
}

} // namespace
} // namespace devilution

void logic_run()
{
	using namespace devilution;
	uint32_t first = 0, count = 100;
	const char *const one = std::getenv("FIT_SEED");

	if (const char *const range = std::getenv("FIT_SEEDS"))
		(void)std::sscanf(range, "%u:%u", &first, &count);

	/* The same start as play.cpp's logic_run, once for every seed. */
	HeadlessMode = true;
	gbIsSpawn = true;
	gbIsHellfire = false;
	gbIsMultiplayer = false;
	gbRunGame = true;
	TablesLoad();
	platform_tables_done();
	SoundsStart();
	options_load();

	for (uint32_t i = 0; i < count; i++) {
		const uint32_t seed = one != nullptr ? static_cast<uint32_t>(std::strtoul(one, nullptr, 16)) : SweepSeed(first + i);
		std::fflush(stdout);
		const pid_t child = fork();
		if (child == 0) {
			SeedPlay(seed);
			std::fflush(stdout);
			_exit(0);
		}
		int status = 0;
		if (child < 0 || waitpid(child, &status, 0) != child || !WIFEXITED(status) || WEXITSTATUS(status) != 0)
			std::printf("fail %08x status %x\n", seed, status);
		if (one != nullptr)
			break;
	}
	std::fflush(stdout);
}
