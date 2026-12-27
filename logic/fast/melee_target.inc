/* The original searches the whole map with a list that takes memory for each tile, up to 25 steps, each time it is asked. This looks no
 * further than the hero's light goes, in the same order, and not at all when no monster is that near. */
constexpr int TargetReach = 12;
constexpr int TargetSide = TargetReach * 2 + 1;

void FindMeleeTarget()
{
	struct SearchNode {
		uint8_t x, y, steps;
	};
	static SearchNode queue[TargetSide * TargetSide];
	uint32_t visited[TargetSide] = {};

	const Player &myPlayer = *MyPlayer;
	const Point start = myPlayer.position.future;

	bool any = false;
	for (size_t i = 0; i < ActiveMonsterCount && !any; i++) {
		const Monster &monster = Monsters[ActiveMonsters[i]];
		any = start.WalkingDistance(monster.position.tile) <= TargetReach && CanTargetMonster(monster);
	}
	if (!any)
		return;

	int maxSteps = TargetReach;
	int rotations = 4;
	bool canTalk = false;
	size_t first = 0, last = 0;

	visited[TargetReach] = 1U << TargetReach;
	queue[last++] = { TargetReach, TargetReach, 0 };
	while (first != last) {
		const SearchNode node = queue[first++];
		const Point from { start.x - TargetReach + node.x, start.y - TargetReach + node.y };

		if (node.steps > maxSteps)
			break;
		for (auto pathDir : PathDirs) {
			const int column = node.x + pathDir.deltaX;
			const int row = node.y + pathDir.deltaY;
			const Point to { from.x + pathDir.deltaX, from.y + pathDir.deltaY };

			if (static_cast<unsigned>(column) >= TargetSide || static_cast<unsigned>(row) >= TargetSide || !InDungeonBounds(to))
				continue;
			const uint32_t bit = 1U << column;
			if ((visited[row] & bit) != 0)
				continue;

			if (!PosOkPlayer(myPlayer, to)) {
				visited[row] |= bit;
				if (dMonster[to.x][to.y] != 0) {
					const int mi = std::abs(dMonster[to.x][to.y]) - 1;
					const Monster &monster = Monsters[mi];
					if (CanTargetMonster(monster)) {
						const bool newCanTalk = CanTalkToMonst(monster);
						if (pcursmonst != -1 && !canTalk && newCanTalk)
							continue;
						const int newRotations = GetRotaryDistance(to);
						if (pcursmonst != -1 && canTalk == newCanTalk && rotations < newRotations)
							continue;
						rotations = newRotations;
						canTalk = newCanTalk;
						pcursmonst = mi;
						if (!canTalk)
							maxSteps = node.steps; // Monsters found, cap search to current steps
					}
				}
				continue;
			}
			if (CanStep(from, to)) {
				visited[row] |= bit;
				queue[last++] = { static_cast<uint8_t>(column), static_cast<uint8_t>(row), static_cast<uint8_t>(node.steps + 1) };
			}
		}
	}
}
