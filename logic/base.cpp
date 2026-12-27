/**
 *    Name:         base.cpp
 *    Description:  What every program made of DevilutionX's logic needs around it: the text, the tables, the game's network of one, and the state's sum.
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

/* std::format's small stand-in, shim/prelude.h's. */
namespace std {
string small_vformat(string_view fmt, small_format_args args)
{
	string out;
	size_t next = 0;
	for (size_t i = 0; i < fmt.size(); i++) {
		if ((fmt[i] == '{' || fmt[i] == '}') && i + 1 < fmt.size() && fmt[i + 1] == fmt[i]) {
			out += fmt[i++];
		} else if (fmt[i] == '{') {
			size_t which = 0, digits = 0;
			for (i++; i < fmt.size() && fmt[i] >= '0' && fmt[i] <= '9'; i++, digits++)
				which = which * 10 + static_cast<size_t>(fmt[i] - '0');
			while (i < fmt.size() && fmt[i] != '}')
				i++;
			which = digits != 0 ? which : next++;
			if (which < args.count)
				out += args.args[which].text;
		} else {
			out += fmt[i];
		}
	}
	return out;
}
} // namespace std

uint32_t logic_ticks;
int logic_event = -1;

namespace devilution {

[[noreturn]] void app_fatal(std::string_view text)
{
	platform_say("app_fatal: %.*s\n", static_cast<int>(text.size()), text.data());
	platform_stop();
}

[[noreturn]] void ErrDlg(const char *title, std::string_view error, std::string_view file, int line)
{
	platform_say("%s: %.*s (%.*s:%d)\n", title, static_cast<int>(error.size()), error.data(), static_cast<int>(file.size()), file.data(), line);
	platform_stop();
}

/* A message's lines are measured as if every letter were 8 dots wide: there is no font, and nothing of the game depends on it. */
#ifndef DIABLO_UI	/* engine/render/text_render.cpp's */
int GetLineWidth(std::string_view text, GameFontTables, int, int *charactersInLine)
{
	if (charactersInLine != nullptr)
		*charactersInLine = static_cast<int>(text.size());
	return static_cast<int>(text.size()) * 8;
}
int GetLineHeight(std::string_view, GameFontTables) { return 12; }
std::string WordWrapString(std::string_view text, unsigned, GameFontTables, int) { return std::string(text); }
#endif

/* The chat's window. */
void ToggleChatLog() {}
void AddMessageToChatLog(std::string_view, Player *, UiFlags) {}

/* There is no mod. */
std::string_view GetActiveModSaveExtension() { return {}; }
namespace paths {
const std::string &PrefPath()
{
	static const std::string none;
	return none;
}
} // namespace paths

namespace lua {
void MonsterDataLoaded() {}
void UniqueMonsterDataLoaded() {}
void ItemDataLoaded() {}
void UniqueItemDataLoaded() {}
void PlayerDataLoaded() {}
void StoreOpened(std::string_view) {}
void OnMonsterTakeDamage(const Monster *, int, int) {}
void OnPlayerGainExperience(const Player *, uint32_t) {}
void OnPlayerTakeDamage(const Player *, int, int) {}
bool OnItemUse(const Player *, const Item *) { return false; }
void LoadModsComplete() {}
void GameDrawComplete() {}
void GameStart() {}
} // namespace lua

void Check(const char *what, const std::expected<void, std::string> &result)
{
	if (!result.has_value()) {
		platform_say("%s: %s\n", what, result.error().c_str());
		platform_stop();
	}
}

/* The state's sum, a field at a time so that neither the order of a word's bytes nor a pointer's size is in it. */
uint32_t Sum()
{
	uint32_t sum = 2166136261u;
	const auto add = [&sum](int32_t value) {
		sum = (sum ^ static_cast<uint32_t>(value)) * 16777619u;
	};

	add(static_cast<int32_t>(ActiveMonsterCount));
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		const Monster &monster = Monsters[ActiveMonsters[i]];
		add(monster.position.tile.x);
		add(monster.position.tile.y);
		add(static_cast<int32_t>(monster.mode));
		add(static_cast<int32_t>(monster.direction));
		add(monster.animInfo.currentFrame);
		add(monster.hitPoints.raw());
	}
	add(MyPlayer->position.tile.x);
	add(MyPlayer->position.tile.y);
	add(static_cast<int32_t>(MyPlayer->_pmode));
	add(static_cast<int32_t>(Missiles.size()));
	add(static_cast<int32_t>(GetLCGEngineState()));
	return sum;
}

void TablesLoad()
{
	LoadTextData();
	LoadSpellData();
	LoadPlayerDataFiles();
	LoadMissileData();
	LoadMonsterData();
	LoadItemData();
	LoadObjectData();
	LoadShrineData();
	LoadQuestData();
}

/* InitSingle (multi.cpp), with no saved hero. */
std::expected<void, std::string> NetworkMake()
{
	int unused = 0;
	sgGameInitInfo.size = sizeof(sgGameInitInfo);
	sgGameInitInfo.nTickRate = 20;
	sgGameInitInfo.nDifficulty = DIFF_NORMAL;
	if (!SNetInitializeProvider(SELCONN_LOOPBACK, &sgGameInitInfo))
		return std::unexpected(std::string("no provider"));
	if (!SNetCreateGame("local", "local", reinterpret_cast<char *>(&sgGameInitInfo), sizeof(sgGameInitInfo), &unused))
		return std::unexpected(std::string("no game"));
	gbIsMultiplayer = false;
	delta_init();
	return {};
}

/* The level's own monsters down to so many: the last ones placed go, so that a pack's leader stays before the ones it leads. */
void MonstersCut(size_t most)
{
	const size_t before = ActiveMonsterCount;

	while (ActiveMonsterCount > most) {
		const Point at = Monsters[ActiveMonsters[--ActiveMonsterCount]].position.tile;
		dMonster[at.x][at.y] = 0;
	}
	MarkWalkabilityChanged();
	platform_say("monsters: %u of the level's, %u kept\n", static_cast<unsigned>(before), static_cast<unsigned>(ActiveMonsterCount));
	for (size_t i = 0; i < LevelMonsterTypeCount; i++)
		platform_say("  kind %u: %s, colours %s\n", static_cast<unsigned>(i), LevelMonsterTypes[i].data().spritePath(), LevelMonsterTypes[i].data().trnFile.c_str());
}

} // namespace devilution
