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
 */
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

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
