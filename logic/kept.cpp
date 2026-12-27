/**
 *    Name:         kept.cpp
 *    Description:  A game kept from one day to the next. The console's memory has 32 KB for all its games, and one level with what is on it
 *                  takes 21 packed: the hero is kept whole, with the quests and the levels' seeds, and wakes up in the town. The levels are
 *                  made again from their seeds, the same rooms with their monsters back, as the original does in its games of many.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include "kept.h"

#include <cstdint>
#include <cstring>
#include <type_traits>

#include "levels/gendung.h"
#include "pack.h"
#include "player.h"
#include "quests.h"

#include "platform.h"

namespace devilution {
namespace {

/* Another form of the bytes is another number, and what was kept before isn't read. */
constexpr uint32_t Magic = 0x44535631;
/* A file with no game in it yet: it holds the room, so that the player knows at the start that there is none, and not with a hero to lose. */
constexpr uint32_t MagicNone = 0x44535630;
constexpr size_t QuestsMost = 24;
constexpr const char *FileName = "DIABLO", *FileComment = "HERO";

struct QuestKept {
	uint8_t active, message, var1, var2;
	uint8_t log, reserved[3];
};

struct Kept {
	uint32_t magic, sum;
	uint32_t seeds[NUMLEVELS];
	QuestKept quests[QuestsMost];
	PlayerPack hero;
};
static_assert(std::is_trivially_copyable_v<Kept>);
static_assert(MAXQUESTS <= QuestsMost);

/* The console tells of no bit that its battery lost. */
uint32_t SumOf(const Kept &kept)
{
	const uint8_t *const bytes = reinterpret_cast<const uint8_t *>(&kept);
	uint32_t sum = 2166136261u;

	for (size_t i = offsetof(Kept, seeds); i < sizeof(kept); i++)
		sum = (sum ^ bytes[i]) * 16777619u;
	return sum;
}

Kept *Room() { return reinterpret_cast<Kept *>(std::malloc(sizeof(Kept))); }

platform_save_t LastSave = PLATFORM_SAVE_NOWHERE;

bool IsWhole(const Kept &kept, uint32_t magic) { return kept.magic == magic && kept.sum == SumOf(kept); }

/* What was kept, whole, or nothing. */
Kept *Read()
{
	Kept *const kept = Room();

	if (kept != nullptr && platform_save_read(FileName, kept, sizeof(*kept)) == PLATFORM_SAVE_OK && IsWhole(*kept, Magic))
		return kept;
	std::free(kept);
	return nullptr;
}

} // namespace

void GameSave()
{
	if (MyPlayerIsDead || MyPlayer->_pHitPoints.whole() <= 0)
		return;

	Kept *const kept = Room();
	if (kept == nullptr)
		return;
	std::memset(static_cast<void *>(kept), 0, sizeof(*kept));
	kept->magic = Magic;
	for (int i = 0; i < NUMLEVELS; i++)
		kept->seeds[i] = DungeonSeeds[i];
	for (int i = 0; i < MAXQUESTS; i++) {
		const Quest &quest = Quests[i];
		kept->quests[i] = { static_cast<uint8_t>(quest._qactive), static_cast<uint8_t>(quest._qmsg), quest._qvar1, quest._qvar2,
			static_cast<uint8_t>(quest._qlog ? 1 : 0), {} };
	}
	PackPlayer(kept->hero, *MyPlayer);
	kept->sum = SumOf(*kept);
	LastSave = platform_save_write(FileName, FileComment, kept, sizeof(*kept));
	platform_say("save: %d\n", static_cast<int>(LastSave));
	std::free(kept);
}

const char *GameSaveSaid()
{
	switch (LastSave) {
	case PLATFORM_SAVE_OK: return "Game saved";
	case PLATFORM_SAVE_NOWHERE: return nullptr;
	case PLATFORM_SAVE_NO_ROOM: return "Not saved: the memory is full";
	case PLATFORM_SAVE_UNFORMATTED: return "Not saved: the memory is not formatted";
	default: return "Not saved: the memory gave an error";
	}
}

bool GameThere()
{
	Kept *const kept = Room();
	if (kept == nullptr)
		return false;

	platform_save_t state = platform_save_read(FileName, kept, sizeof(*kept));
	bool there = false;
	if (state == PLATFORM_SAVE_OK) {
		there = IsWhole(*kept, Magic);
		if (!there && !IsWhole(*kept, MagicNone))
			state = PLATFORM_SAVE_OTHER;
	} else if (state == PLATFORM_SAVE_NONE) {
		std::memset(static_cast<void *>(kept), 0, sizeof(*kept));
		kept->magic = MagicNone;
		kept->sum = SumOf(*kept);
		state = platform_save_write(FileName, FileComment, kept, sizeof(*kept));
	}
	std::free(kept);

	platform_say("the game kept: %d, %s\n", static_cast<int>(state), there ? "there" : "none");
	switch (state) {
	case PLATFORM_SAVE_OK:
	case PLATFORM_SAVE_NOWHERE: break;
	case PLATFORM_SAVE_OTHER: platform_notice("NOREAD"); break;
	case PLATFORM_SAVE_NO_ROOM: platform_notice("NOROOM"); break;
	case PLATFORM_SAVE_UNFORMATTED: platform_notice("NOFORMAT"); break;
	default: platform_notice("NOSAVE"); break;
	}
	return there;
}

bool GameLoad()
{
	Kept *const kept = Read();
	if (kept == nullptr)
		return false;
	for (int i = 0; i < NUMLEVELS; i++)
		DungeonSeeds[i] = kept->seeds[i];
	/* Which quests there are comes from the seeds. */
	InitQuests();
	for (int i = 0; i < MAXQUESTS; i++) {
		const QuestKept &from = kept->quests[i];
		Quest &quest = Quests[i];
		quest._qactive = static_cast<quest_state>(from.active);
		quest._qmsg = static_cast<_speech_id>(from.message);
		quest._qvar1 = from.var1;
		quest._qvar2 = from.var2;
		quest._qlog = from.log != 0;
	}
	UnPackPlayer(kept->hero, *MyPlayer);

	/* Again as it was kept: a hero that changes by being kept would be another one every day. */
	PlayerPack again;
	PackPlayer(again, *MyPlayer);
	unsigned others = 0;
	for (size_t i = 0; i < sizeof(again); i++)
		others += reinterpret_cast<const uint8_t *>(&again)[i] != reinterpret_cast<const uint8_t *>(&kept->hero)[i] ? 1 : 0;
	platform_say("the hero of before: level %d, %d in gold, %d things, %u bytes others\n", MyPlayer->getCharacterLevel(), MyPlayer->_pGold,
	    MyPlayer->_pNumInv, others);
	std::free(kept);
	return true;
}

} // namespace devilution
