/**
 *    Name:         monkey.cpp
 *    Description:  The sweep's player (tests/sweep/sweep.sh play): logic/bot.cpp, which goes down both levels and back up, and now and then
 *                  somebody who presses anything, for the windows, the shops, the spells, the things thrown away and the pause. Before each
 *                  tick it looks for what the disc wouldn't have in the cartridge: a piece the tiles weren't kept for, an object whose
 *                  pictures were cut out, and missiles whose picture isn't in MISSILE1.ART. It reads the game's state and changes nothing.
 *    Version:      0.1.0
 *    Created:      31-12-2026
 *    Author:       Sebastian Toyos
 *
 *    MONKEY=<number> is where its own random numbers start: the same number and the same game's seed press the same.
 */
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

#define bot_pad walker_pad
#include "../../logic/bot.cpp"
#undef bot_pad

#include "missiles.h"
#include "store.h"
#include "tables/misdat.h"
#include "tables/objdat.h"

/* The sanitizers keep code that the link otherwise drops, and it asks for the window's renderer, which no game here has. */
void *NoRenderer asm("_ZN10devilution8rendererE");

namespace {

constexpr int DoorFirst = 391, DoorEnd = 412;	/* game/scene.cpp: DoorPieces to DoorPiecesEnd */
constexpr uint32_t BurstEvery = 400, BurstLong = 160, PressLong = 4;

/* What the level had as it was made: all that the disc keeps the art of. */
int Level = -1, LevelType = -1;
std::set<int> Pieces, Objs;
uint32_t Noise;

uint32_t Roll()
{
	Noise ^= Noise << 13;
	Noise ^= Noise >> 17;
	Noise ^= Noise << 5;
	return Noise;
}

std::set<std::string> MissilesFirst()
{
	std::set<std::string> names;
	uint8_t head[20], record[16];
	FILE *const file = std::fopen("data/disc/art/MISSILE1.ART", "rb");

	if (file == nullptr || std::fread(head, sizeof(head), 1, file) != 1)
		std::exit(4);
	for (uint32_t left = head[10] << 8 | head[11]; left != 0 && std::fread(record, sizeof(record), 1, file) == 1; left--)
		names.insert(std::string(reinterpret_cast<char *>(record), strnlen(reinterpret_cast<char *>(record), 8)));
	std::fclose(file);
	return names;
}

void Look(uint32_t tick)
{
	static std::set<std::string> said;
	const auto once = [](const std::string &what) {
		if (said.insert(what).second)
			platform_say("hole: %s\n", what.c_str());
	};

	if (Level != currlevel || LevelType != leveltype || Pieces.empty()) {
		Level = currlevel;
		LevelType = leveltype;
		Pieces.clear();
		Objs.clear();
		for (int x = 0; x < MAXDUNX; x++)
			for (int y = 0; y < MAXDUNY; y++)
				Pieces.insert(dPiece[x][y]);
		/* And what a door shows closed: game/scene.cpp keeps it too, whatever the door is now. */
		for (int i = 0; leveltype != DTYPE_TOWN && i < ActiveObjectCount; i++) {
			const Object &door = Objects[ActiveObjects[i]];
			if (door._otype == OBJ_L1LDOOR || door._otype == OBJ_L1RDOOR) {
				Pieces.insert(door._oVar1 - 1);
				Pieces.insert(door._oVar2 - 1);
			}
		}
		if (leveltype != DTYPE_TOWN)
			for (int i = 0; i < ActiveObjectCount; i++)
				Objs.insert(AllObjects[Objects[ActiveObjects[i]]._otype].ofindex);
		/* The kept levels have 0x18000 bytes of the cartridge (logic/saturn.c); a level that doesn't fit is made anew. */
		platform_say("on level %d, tick %lu, kept %zu\n", currlevel, static_cast<unsigned long>(tick), StoreUsed());
		return;
	}
	if (tick % 8 == 0 && leveltype != DTYPE_TOWN) {
		for (int x = 0; x < MAXDUNX; x++)
			for (int y = 0; y < MAXDUNY; y++)
				if (Pieces.count(dPiece[x][y]) == 0 && (dPiece[x][y] < DoorFirst || dPiece[x][y] >= DoorEnd))
					once("piece " + std::to_string(dPiece[x][y]) + " on level " + std::to_string(currlevel));
		for (int i = 0; i < ActiveObjectCount; i++) {
			const int index = AllObjects[Objects[ActiveObjects[i]]._otype].ofindex;
			if (Objs.count(index) == 0)
				once("object " + std::to_string(index) + " on level " + std::to_string(currlevel));
		}
	}
	/* MISSILE1.ART's animations by name; the other file's are drawn only where there is room for it. */
	static const std::set<std::string> first = MissilesFirst();
	for (const Missile &missile : Missiles)
		if (missile._miDrawFlag && missile._miAnimType != MissileGraphicID::None) {
			const std::string name(GetMissileSpriteData(missile._miAnimType).name);
			if (!name.empty() && first.count(name) == 0)
				once("missile graphic " + name);
		}
}

} // namespace

uint32_t bot_pad(uint32_t tick)
{
	static uint32_t held;

	if (tick == 0) {
		const char *const start = std::getenv("MONKEY");
		Noise = start != nullptr ? static_cast<uint32_t>(std::strtoul(start, nullptr, 0)) * 2654435761u + 1 : 1;
	}
	Look(tick);
	const uint32_t walk = walker_pad(tick);
	if (tick % BurstEvery < BurstEvery - BurstLong || MyPlayerIsDead)
		return walk;
	if (tick % PressLong == 0) {
		const uint32_t roll = Roll();
		/* Mostly one button, and the pad's directions; the pause less often, or the game would stand. */
		static constexpr uint32_t Buttons_[] = { PLATFORM_PAD_A, PLATFORM_PAD_B, PLATFORM_PAD_C, PLATFORM_PAD_X, PLATFORM_PAD_Y, PLATFORM_PAD_Z,
			PLATFORM_PAD_L, PLATFORM_PAD_R, PLATFORM_PAD_UP, PLATFORM_PAD_DOWN, PLATFORM_PAD_LEFT, PLATFORM_PAD_RIGHT };
		held = Buttons_[roll % (sizeof(Buttons_) / sizeof(*Buttons_))];
		if ((roll >> 8) % 8 == 0)
			held |= PLATFORM_PAD_L;
		if ((roll >> 16) % 64 == 0)
			held = PLATFORM_PAD_START;
		if ((roll >> 24) % 4 == 0)
			held = 0;
	}
	return held;
}
