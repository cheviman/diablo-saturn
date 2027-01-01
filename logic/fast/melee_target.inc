/* Whom the pad points at: the direction that is pressed, or with none the one that the hero faces. The original took the nearest and looked at
 * the direction only between those of the same steps, so that nobody could go for the archer behind a zombie
 * (https://github.com/cheviman/diablo-saturn/issues/9). */
struct TargetAim {
	Direction direction;
	bool pressed;
};

/* How far somebody that is pointed at is taken before a nearer one: what is on the screen. */
constexpr int AimReach = 6;
/* The eighths of a turn to each side that still are that way. */
constexpr int AimSide = 1;

TargetAim TargetAimGet()
{
	const AxisDirection way = GetMoveDirection();

	if (way.x == AxisDirectionX_NONE && way.y == AxisDirectionY_NONE)
		return { MyPlayer->_pdir, false };
	return { FaceDir[static_cast<std::size_t>(way.x)][static_cast<std::size_t>(way.y)], true };
}

bool AimHas(const TargetAim &aim, Point at)
{
	const Point from = MyPlayer->position.future;
	const int turn = std::abs(static_cast<int>(aim.direction) - static_cast<int>(GetDirection(from, at)));

	return from != at && std::min(turn, 8 - turn) <= AimSide;
}

/* The best until now: the original's order, whom can be hit before whom can be talked to, then the fewest steps, then the smallest turn. */
struct TargetBest {
	int monster = -1;
	int steps = 0;
	int rotations = 0;
	bool canTalk = false;

	void consider(int other, int otherSteps, Point at)
	{
		const bool otherTalks = CanTalkToMonst(Monsters[other]);
		const int otherRotations = GetRotaryDistance(at);
		if (monster != -1) {
			if (!canTalk && otherTalks)
				return;
			if (canTalk == otherTalks && (steps < otherSteps || (steps == otherSteps && rotations < otherRotations)))
				return;
		}
		*this = { other, otherSteps, otherRotations, otherTalks };
	}
};

/* One who is beside the hero, and hits, goes before one further away that is only looked at; not before one that is pointed at. */
int TargetChoose(const TargetAim &aim, const TargetBest &near, const TargetBest &aimed, int beside)
{
	if (aimed.monster == -1 || (aimed.canTalk && !near.canTalk))
		return near.monster;
	return aim.pressed || near.steps > beside ? aimed.monster : aimed.steps <= beside ? aimed.monster : near.monster;
}

void FindRangedTarget()
{
	constexpr int Beside = 1;
	const TargetAim aim = TargetAimGet();
	TargetBest near, aimed;

	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		const int mi = ActiveMonsters[i];
		const Monster &monster = Monsters[mi];

		if (!CanTargetMonster(monster))
			continue;
		const Point at = monster.position.future;
		const int distance = GetDistanceRanged(at);
		near.consider(mi, distance, at);
		if (AimHas(aim, at))
			aimed.consider(mi, distance, at);
	}
	if (near.monster != -1)
		pcursmonst = TargetChoose(aim, near, aimed, Beside);
}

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
	const TargetAim aim = TargetAimGet();

	/* The search ends at the nearest, and goes on past it only when there is somebody the way that is pointed at. */
	bool any = false, anyAimed = false;
	for (size_t i = 0; i < ActiveMonsterCount && !anyAimed; i++) {
		const Monster &monster = Monsters[ActiveMonsters[i]];
		const Point at = monster.position.tile;
		const int distance = start.WalkingDistance(at);
		if (distance > TargetReach || (any && distance > AimReach) || !CanTargetMonster(monster))
			continue;
		any = true;
		anyAimed = distance <= AimReach && AimHas(aim, at);
	}
	if (!any)
		return;

	TargetBest near, aimed;
	int maxSteps = TargetReach;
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
					if (CanTargetMonster(Monsters[mi])) {
						near.consider(mi, node.steps, to);
						if (node.steps < AimReach && AimHas(aim, to))
							aimed.consider(mi, node.steps, to);
						// Monsters found, cap search to current steps
						if (aimed.monster != -1 && !aimed.canTalk)
							maxSteps = std::min<int>(maxSteps, aimed.steps);
						else if (near.monster != -1 && !near.canTalk)
							maxSteps = std::min<int>(maxSteps, anyAimed && (aim.pressed || near.steps > 0) ? std::max(near.steps, AimReach - 1) : near.steps);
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
	if (near.monster != -1)
		pcursmonst = TargetChoose(aim, near, aimed, 0);
}

/* With no target looked for (logic/pad.h's TargetSought), whom a blow would find: who is on the next tile, or with a bow the first one the way
 * the arrow goes. */
int BlowFinds()
{
	const Direction way = TargetAimGet().direction;
	const int reach = MyPlayer->UsesRangedWeapon() ? TargetReach : 1;
	Point at = MyPlayer->position.future;

	for (int step = 0; step < reach; step++) {
		at += way;
		if (!InDungeonBounds(at))
			break;
		const int monster = std::abs(dMonster[at.x][at.y]) - 1;
		if (monster >= 0 && CanTargetMonster(Monsters[monster]))
			return monster;
		if (TileHasAny(at, TileProperties::BlockMissile))
			break;
	}
	return -1;
}
