int FindPath(tl::function_ref<bool(Point, Point)> canStep, tl::function_ref<bool(Point)> posOk, Point startPosition, Point destinationPosition, int8_t *path, size_t maxPathLength)
{
	const PointT start { startPosition };
	const PointT dest { destinationPosition };

	const CostType initialHeuristicCost = GetHeuristicCost(start, dest);
	if (initialHeuristicCost > PathDiagonalStepCost * maxPathLength) {
		// Heuristic cost never underestimates the true cost, so we can give up early.
		return 0;
	}
	if (start.x >= GridSize || start.y >= GridSize || dest.x >= GridSize || dest.y >= GridSize) return 0;

	// A destination with no free tile beside it (a hero with a crowd around) has no path. Said here it costs 8 looks; found by
	// the search it costs every tile within reach of the start.
	if (start != dest) {
		bool open = false;
		for (const DisplacementOf<int8_t> d : PathDirs) {
			const int x = dest.x + d.deltaX;
			const int y = dest.y + d.deltaY;
			if (x < 0 || y < 0 || x >= GridSize || y >= GridSize) continue;
			if ((x == start.x && y == start.y) || posOk(Point { x, y })) {
				open = true;
				break;
			}
		}
		if (!open) return 0;
	}

	// Only the columns a path this long can reach are cleared.
	{
		const int reach = static_cast<int>(maxPathLength) + 2;
		const int from = std::max(start.x - reach, 0);
		const int to = std::min(start.x + reach + 1, GridSize);
		std::fill(&PathTiles[from][0], &PathTiles[from][0] + ((to - from) * GridSize), TileUnknown);
	}
	std::array<uint8_t, 64> buckets {};
	StaticVector<FrontierNode, MaxPathNodes> frontier;
	const auto bucketOf = [&buckets](int x, int y) -> uint8_t & { return buckets[((x & 0b111) << 3) | (y & 0b111)]; };

	frontier.emplace_back(FrontierNode { .cost = (static_cast<uint32_t>(initialHeuristicCost) << 16) | initialHeuristicCost,
	    .tie = (static_cast<uint32_t>(start.x) << 8) | start.y });
	PathTiles[start.x][start.y] = TileStart;
	PathCosts[start.x][start.y] = 0;
	bucketOf(start.x, start.y)++;

	while (!frontier.empty()) {
		const FrontierNode cur = frontier.front(); // argmin(node.f) for node in openSet
		const int curX = (cur.tie >> 8) & 0xFF;
		const int curY = cur.tie & 0xFF;

		// Nodes come out from the least f up, and f never overestimates: past the cost of the longest path allowed, whatever is left
		// would have more steps than it, and the answer is 0. Not for the player's own path: there "too long" and "none" differ in
		// what they leave in the path, and the player keeps walking or stops by it.
		if (maxPathLength < MaxPathLengthPlayer && (cur.cost >> 16) > PathDiagonalStepCost * maxPathLength) return 0;

		if (curX == dest.x && curY == dest.y) {
			size_t len = 0;
			int x = curX;
			int y = curY;
			while (PathCosts[x][y] != 0) {
				if (len == maxPathLength) {
					// Path too long.
					len = 0;
					break;
				}
				const Displacement d = PathDirs[PathTiles[x][y] - 1];
				path[len++] = GetPathDirection({ 0, 0 }, { d.deltaX, d.deltaY });
				x -= d.deltaX;
				y -= d.deltaY;
			}
			std::reverse(path, path + len);
			std::fill(path + len, path + maxPathLength, -1);
			return static_cast<int>(len);
		}

		std::pop_heap(frontier.begin(), frontier.end(), FrontierAfter {});
		frontier.pop_back();
		const CostType curG = PathCosts[curX][curY];

		// If this node is already at the maximum number of steps, we can skip processing it.
		// We don't keep track of the maximum number of steps, so we approximate it.
		if (curG >= PathDiagonalStepCost * maxPathLength) continue;

		// When we discover a better path to a node, we push the node to the heap
		// with the new `f` value even if the node is already in the heap: the older one is discarded here.
		if (curG + (cur.cost & 0xFFFF) > (cur.cost >> 16)) continue;

		for (uint8_t dir = 0; dir < 8; dir++) {
			const int x = curX + PathDirs[dir].deltaX;
			const int y = curY + PathDirs[dir].deltaY;
			if (x < 0 || y < 0 || x >= GridSize || y >= GridSize) continue;
			uint8_t &tile = PathTiles[x][y];
			if (tile == TileBlocked) continue;
			// PathDirs has the four diagonal steps first.
			const CostType g = curG + (dir < 4 ? PathDiagonalStepCost : PathAxisAlignedStepCost);
			const bool reached = tile != TileUnknown && tile != TileFree;
			// A tile already reached for less stays as it is, whatever the step would say.
			if (reached && PathCosts[x][y] <= g) continue;

			const PointT neighborPos { static_cast<CoordType>(x), static_cast<CoordType>(y) };
			if (neighborPos == dest) {
				// We allow targeting a non-walkable node if it is the destination.
				if (posOk(neighborPos) && !canStep(Point { curX, curY }, neighborPos)) continue;
			} else {
				if (tile == TileUnknown) {
					if (!posOk(neighborPos)) {
						tile = TileBlocked;
						continue;
					}
					tile = TileFree;
				}
				if (!canStep(Point { curX, curY }, neighborPos)) continue;
			}
			if (!reached) {
				uint8_t &bucket = bucketOf(x, y);
				if (bucket >= BucketCapacity) continue;
				bucket++;
			}
			tile = dir + 1;
			PathCosts[x][y] = g;
			if (frontier.size() < MaxPathNodes) {
				const CostType h = GetHeuristicCost(neighborPos, dest);
				frontier.emplace_back(FrontierNode { .cost = (static_cast<uint32_t>(g + h) << 16) | h,
				    .tie = (static_cast<uint32_t>(dir < 4 ? 0 : 1) << 16) | (static_cast<uint32_t>(x) << 8) | static_cast<uint32_t>(y) });
				std::push_heap(frontier.begin(), frontier.end(), FrontierAfter {});
			}
		}
	}

	return 0; // no path
}

