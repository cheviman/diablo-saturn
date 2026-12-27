`IsDiagonalStep` (line 118): Returns whether two points differ in both x and y; called from `GetDistance` and the frontier comparator. Costly things: none (no divides, no floats, no 64-bit, no big arrays). Frequency per game tick: not shown.

`GetDistance` (line 126): Returns 101 for diagonal steps, 100 for axis-aligned steps; called from `FindPath` for each neighbor. Costly things: none (no divides, no floats, no 64-bit, no big arrays). Frequency per game tick: not shown.

`GetHeuristicCost` (line 136): Admissible heuristic estimating remaining path cost via diagonal + axis-aligned steps; called from `FindPath` for frontier comparisons and neighbor f-scores. Costly things: `std::abs` (two calls), `std::min` (one call); no divides, no floats, no 64-bit, no big arrays. Frequency per game tick: not shown.

`ReconstructPath` (line 155): Walks backwards from destination to start through `ExploredNodes`, fills `path` with direction codes, then reverses and pads. Costly things: calls through `tl::function_ref` (indirect pointer calls to `explored.find`), `std::reverse`, `std::fill`. Frequency per game tick: not shown.

`GetPathDirection` (line 178): Maps a start-to-destination displacement to one of 8 direction codes via a 9-element lookup table. Costly things: none (no divides, no floats, no 64-bit, no big arrays). Frequency per game tick: not shown.

`FindPath` (line 184): A* pathfinding from start to destination over a grid; returns path length or 0. Costly things: `StaticVector<FrontierNode, 1024>` on stack (8192 bytes, each `FrontierNode` is 8 bytes); `ExploredNodes` with 64 `StaticVector` buckets each holding 48 entries of 6 bytes (18432 bytes total); `std::push_heap`/`std::pop_heap` with a comparator that calls `GetHeuristicCost` (two `std::abs` + `std::min`) and `explored.find` (linear scan within bucket); indirect calls through `tl::function_ref` for `canStep` and `posOk` per neighbor; the inner loop iterates up to 8 `PathDirs` per popped frontier node. Frequency per game tick: not shown.

`FindClosestValidPosition` (line 285): Finds the closest valid position within a radius range using a spiral crawl. Costly things: indirect call through `tl::function_ref` for `posOk`; calls `Crawl` (implementation not shown). Frequency per game tick: not shown.

`TestPathGetHeuristicCost` (line 296): Test-only wrapper that forwards to `GetHeuristicCost`. Costly things: same as `GetHeuristicCost` (`std::abs`, `std::min`). Frequency per game tick: not shown (guarded by `BUILD_TESTING`).