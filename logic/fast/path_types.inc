/** The dungeon's side, dPlayer's and dMonster's: no path leaves it. */
constexpr int GridSize = 112;

/**
 * A node of the heap with its whole order in two words, the smallest first: `cost` is f and then the heuristic, `tie` the
 * step that isn't diagonal and then the coordinates.
 */
struct FrontierNode {
	uint32_t cost;
	uint32_t tie;
};

struct FrontierAfter {
	bool operator()(const FrontierNode &a, const FrontierNode &b) const
	{
		return a.cost != b.cost ? a.cost > b.cost : a.tie > b.tie;
	}
};

/**
 * What is known of each tile, one byte: the step it is reached by (an index in PathDirs, plus 1), or one of these. A tile
 * costs one look here and not a search, and what stands on it is asked once in the whole path.
 */
constexpr uint8_t TileUnknown = 0;
constexpr uint8_t TileStart = 9;
constexpr uint8_t TileFree = 10;
constexpr uint8_t TileBlocked = 11;

uint8_t PathTiles[GridSize][GridSize];
/** The lowest cost from the start to each tile that is reached. */
CostType PathCosts[GridSize][GridSize];

/**
 * How many tiles a path may reach of those whose coordinates end in the same three bits. It is the capacity of the hash table
 * this grid stands for: past it the original leaves a tile out, and so does this.
 */
constexpr uint8_t BucketCapacity = 3 * MaxPathNodes / 64;

