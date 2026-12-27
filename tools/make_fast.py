# Name:         make_fast.py
# Description:  DevilutionX's files with the logic's faster path finder, enemy choice and walk tags, in patched/: py tools/make_fast.py, from
#               the project's folder. upstream/ stays as it is; the difference is also left in patches/logic-fast.patch.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
from patching import SOURCE, files_write, once, text_get

path = text_get(SOURCE + "engine/path.cpp")
first = path.index("struct FrontierNode {")
last = path.index("bool IsDiagonalStep(")
path = path[:first] + text_get("logic/fast/path_types.inc") + path[last:]
first = path.index("int ReconstructPath(")
last = path.index("} // namespace\n", first)
path = path[:first] + path[last:]
first = path.index("int FindPath(")
last = path.index("std::optional<Point> FindClosestValidPosition(")
path = path[:first] + text_get("logic/fast/path_find.inc") + path[last:]
path = once(path, "using NodeIndexType = uint16_t;\n", "")

monster = text_get(SOURCE + "monster.cpp")
monster = once(monster, "void UpdateEnemy(Monster &monster)\n{\n", """/**
 * Whether a monster on the player's side can be about. Only ProcessMonsters() looks, once a tick: nothing in its loop makes one,
 * the spells that do are the players'. Everywhere else it stays true and UpdateEnemy() goes through every monster.
 */
bool MinionsAbout = true;

void UpdateEnemy(Monster &monster)
{
""")
monster = once(monster, """	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		const unsigned monsterId = ActiveMonsters[i];
		Monster &otherMonster = Monsters[monsterId];
		if (&otherMonster == &monster)
			continue;
""", """	// A monster that isn't a golem or berserk only ever takes a golem as its enemy: with none about, there is nobody to look at.
	const bool onlyMinions = (monster.flags & (MFLAG_GOLEM | MFLAG_BERSERK)) == 0;
	const size_t others = onlyMinions && !MinionsAbout ? 0 : ActiveMonsterCount;
	for (size_t i = 0; i < others; i++) {
		const unsigned monsterId = ActiveMonsters[i];
		Monster &otherMonster = Monsters[monsterId];
		if (onlyMinions && (otherMonster.flags & MFLAG_GOLEM) == 0)
			continue;
		if (&otherMonster == &monster)
			continue;
""")
monster = once(monster, """	assert(ActiveMonsterCount <= MaxMonsters);
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		Monster &monster = Monsters[ActiveMonsters[i]];
		FollowTheLeader(monster);
""", """	assert(ActiveMonsterCount <= MaxMonsters);
	MinionsAbout = false;
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		if ((Monsters[ActiveMonsters[i]].flags & MFLAG_GOLEM) != 0)
			MinionsAbout = true;
	}
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		Monster &monster = Monsters[ActiveMonsters[i]];
		FollowTheLeader(monster);
""")
monster = once(monster, """			monster.animInfo.processAnimation((monster.flags & MFLAG_LOCK_ANIMATION) != 0);
		}
	}

	DeleteMonsterList();
}
""", """			monster.animInfo.processAnimation((monster.flags & MFLAG_LOCK_ANIMATION) != 0);
		}
	}
	MinionsAbout = true;

	DeleteMonsterList();
}
""")

player = text_get(SOURCE + "player.cpp")
player = once(player, """	for (int y = 0; y < MAXDUNY; y++) {
		for (int x = 0; x < MAXDUNX; x++) {
			if (PlayerAtPosition({ x, y }) == &player)
				dPlayer[x][y] = 0;
		}
	}
	MarkWalkabilityChanged();
""", """	// The map is nearly all zeros: four tiles are looked at in one read, and only one that isn't zero is asked whose it is.
	static_assert(sizeof(dPlayer) == MAXDUNX * MAXDUNY && sizeof(dPlayer) % sizeof(uint32_t) == 0);
	const int id = player.getId() + 1;
	int8_t *tiles = &dPlayer[0][0];
	for (size_t i = 0; i < sizeof(dPlayer); i += sizeof(uint32_t)) {
		uint32_t four;
		memcpy(&four, __builtin_assume_aligned(tiles + i, sizeof(uint32_t)), sizeof(four));
		if (four == 0)
			continue;
		for (size_t j = i; j < i + sizeof(uint32_t); j++) {
			if (tiles[j] == id || tiles[j] == -id)
				tiles[j] = 0;
		}
	}
	MarkWalkabilityChanged();
""")

tiles = text_get(SOURCE + "levels/dun_tile_data.cpp")
tiles = once(tiles, "int8_t dPlayer[MAXDUNX][MAXDUNY];", "alignas(uint32_t) int8_t dPlayer[MAXDUNX][MAXDUNY]; // FixPlrWalkTags() reads it four tiles at a time")

files_write("patched", "logic-fast.patch", (("engine/path.cpp", path), ("monster.cpp", monster), ("player.cpp", player), ("levels/dun_tile_data.cpp", tiles)))
