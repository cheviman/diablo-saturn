# Line-by-Line Equivalence Analysis: `FindPath` and `UpdateEnemy`

---

## 1. Start equals destination

**Lines:** 148–151 (guard), 157–169 (new open check), 224–241 (new path reconstruction)

**YES.** The original returns 0 immediately when `start == dest` (line 148–151 is unchanged). The new code preserves that guard, but the early open-destination check at lines 157–169 is guarded by `if (start != dest)` so it is skipped. The reconstruction at line 224 would never be reached. **However**, the new code adds a bounds check at line 153 (`start.x >= GridSize || ...`) that the original lacks. If the original received coordinates ≥ 112, it would enter the search and return a path; the new code returns 0. Whether the original ever receives such coordinates **cannot be determined** from this patch alone, but the behaviour is different.

**Verdict: YES** (the new bounds check at line 153 can cause a different return value for coordinates ≥ 112).

---

## 2. Destination not walkable (no free tile beside it)

**Lines:** 157–169 (new early-out)

**YES.** The original has no such check; it always enters the A* search, and the search may find a path to the destination even when no tile adjacent to it is free (because the destination is treated specially — line 283–285 allows stepping to the destination even if `!posOk`). The new code returns 0 early if no tile adjacent to the destination is free or is the start. This can differ when the destination is enclosed by blocked tiles but the start can still reach it via the special destination rule.

**Verdict: YES.**

---

## 3. Destination not walkable (reachable via the special rule)

**Lines:** 157–169 vs. 283–285

**YES.** This is the concrete manifestation of item 2. The original allows the search to reach a non-walkable destination as long as one of its neighbours is reachable. The new code short-circuits before the search if no neighbour of the destination is free (or is the start). A scenario where the destination is surrounded by walls but one of its neighbours is the start tile itself would pass the new check (the `start != dest` guard means the start is checked), but a scenario where the destination is surrounded by walls and the only open neighbour is further away would fail the new check while the original would succeed.

**Verdict: YES** (same root cause as 2).

---

## 4. Node ordering / tie-breaking on the heap

**Lines:** 186–207 (original comparator) vs. 35–39 (new `FrontierAfter`) and 210–211, 328–329 (new node encoding)

**YES.** The original comparator breaks ties in this order: (1) lower `f`, (2) lower heuristic `h`, (3) diagonal step preferred over axis-aligned, (4) lower `x`, (5) lower `y`. The new comparator breaks ties by: (1) lower `cost` (which packs `f` in the high 16 bits and `h` in the low 16 bits — so lower `f` first, then lower `h`), (2) lower `tie` (which packs a diagonal flag in the high 16 bits, then `x` in bits 8–15, then `y` in bits 0–7). The diagonal flag is 0 for diagonal, 1 for axis-aligned, so lower `tie` prefers diagonal — matching the original. The `x` and `y` ordering also matches. **However**, the original compares `f` and `h` as separate `CostType` values, while the new code packs them into a single `uint32_t`. If `f` or `h` exceeds 16 bits (possible if `PathDiagonalStepCost * maxPathLength` overflows `uint16_t`), the packed comparison would differ. For normal values within `uint16_t` range, the ordering is equivalent.

**Verdict: NO** (for values that fit in 16 bits, which is the expected domain given `CostType` is `uint16_t`; overflow would be a pre-existing bug).

---

## 5. Stale nodes (nodes already in the heap with a worse cost)

**Lines:** 258 (original: `if (curG + GetHeuristicCost(cur.position, dest) > cur.f) continue`) vs. 268 (new: `if (curG + (cur.cost & 0xFFFF) > (cur.cost >> 16)) continue`)

**NO.** The original stores `f` as a single `CostType` and recomputes `g + h` to check staleness. The new code packs `f` in the high 16 bits and `h` in the low 16 bits of `cost`. The check `curG + (cur.cost & 0xFFFF) > (cur.cost >> 16)` is equivalent to `curG + h > f`, which is the same staleness test. The logic is identical.

**Verdict: NO.**

---

## 6. Full bucket (hash table capacity exceeded)

**Lines:** 79–82 (original `canInsert`) vs. 319–322 (new bucket check)

**YES.** The original checks `canInsert` only when the node is **not yet explored** (line 293: `if (explored.find(neighborPos); it == explored.end())`). If the node is already explored, `canInsert` is not checked — the explored entry is updated in place. The new code checks `bucket >= BucketCapacity` only when `!reached` (line 319). But "reached" in the new code means `tile != TileUnknown && tile != TileFree`, which includes `TileStart` and `TileBlocked`. A tile that was previously marked `TileFree` (walkable but not yet assigned a step) would have `reached = false` and would be subject to the bucket check again. In the original, a tile that was in `ExploredNodes` would not be subject to `canInsert` on a second visit — it would just be updated. The new code can therefore reject a tile that the original would accept (a tile first seen as `TileFree`, then revisited with a better cost, hits a full bucket and is skipped).

**Verdict: YES.**

---

## 7. Full heap (`MaxPathNodes` exceeded)

**Lines:** 311–314 (original) vs. 326–330 (new)

**NO.** Both check `frontier.size() < MaxPathNodes` before pushing. Both silently drop nodes when the heap is full. The behaviour is identical.

**Verdict: NO.**

---

## 8. Coordinates at 0

**Lines:** 262 (original: underflow guard for `x == 0` or `y == 0`) vs. 273 (new: `x < 0 || y < 0 || x >= GridSize || y >= GridSize`)

**NO.** The original guards against `uint8_t` underflow by checking `cur.position.x == 0 && d.deltaX < 0`. The new code uses `int` for `x` and `y`, so `curX + (-1)` when `curX == 0` gives `-1`, which is caught by `x < 0`. The effect is the same: no step off the grid at coordinate 0.

**Verdict: NO.**

---

## 9. Coordinates at 111 (max valid coordinate with GridSize=112)

**Lines:** 273 (new bounds check) vs. original (which relies on `posOk` and the grid size being implicitly 112 from the original codebase)

**NO.** `111 + 1 = 112`, which fails `x >= GridSize` (112). The original would also reject this via `posOk` or similar bounds checking. Both prevent stepping to coordinate 112.

**Verdict: NO.**

---

## 10. Columns cleared at the start vs. farthest tile reachable

**Lines:** 172–177 (new column clearing)

**YES.** The new code clears columns from `start.x - reach` to `start.x + reach` where `reach = maxPathLength + 2`. The original does not clear columns at all — it uses a hash table (`ExploredNodes`) that is zero-initialized (via `StaticVector` default construction) and starts fresh each call. The new code's column clearing is an optimization to avoid clearing the full 112×112 grid. However, `PathCosts` is **never cleared** — only `PathTiles` is cleared. If a tile is outside the cleared column range but still has a stale `PathCosts` value, and its `PathTiles` entry happens to be cleared to `TileUnknown`, the code at line 280 checks `PathCosts[x][y] <= g` for tiles where `reached` is true. But `reached` is `tile != TileUnknown && tile != TileFree`, and the tile was just cleared to `TileUnknown`, so `reached` is false — the stale `PathCosts` is never consulted. For tiles within the cleared range, the same logic applies. **However**, the `PathTiles` clearing uses `std::fill` on a rectangular region of columns. If the destination or any reachable tile lies outside this column range (e.g., the path wraps or the reach calculation is wrong), stale `PathTiles` values from a previous call would persist. The reach of `maxPathLength + 2` should cover all tiles reachable in `maxPathLength` steps (each step moves at most 1 in x), so the `+2` provides margin. But `PathCosts` outside the cleared columns retains stale values from previous calls. Since `PathTiles` outside the cleared columns is also stale (not cleared), a tile outside the range could appear as `TileFree` or have a step direction from a previous call, and `reached` would be true, causing the stale `PathCosts` to be compared. This is a real bug if the column range doesn't cover all tiles that could have been set in a previous call.

**Verdict: YES.** The column clearing only covers `PathTiles`, not `PathCosts`, and tiles outside the cleared columns retain stale state from previous invocations.

---

## 11. `UpdateEnemy` with golems or berserk monsters present

**Lines:** 344 (`MinionsAbout` declaration), 355–361 (new filtering in `UpdateEnemy`), 369–373 (setting `MinionsAbout`), 381 (resetting `MinionsAbout`)

**YES.** The original iterates over all active monsters to find a target. The new code, when `MinionsAbout` is false (set during `ProcessMonsters`), skips the inner loop entirely for monsters that are not golems or berserk (`onlyMinions` is true). This means a non-golem, non-berserk monster will not find any target in the inner loop and will fall through to whatever comes after. The original would find a target (any other monster) in the inner loop. This changes the behaviour of `UpdateEnemy` for those monsters during the `ProcessMonsters` tick.

Additionally, even when `MinionsAbout` is true, the new code at lines 360–361 skips non-golem monsters in the inner loop when `onlyMinions` is true. The original does not skip any monsters. So a non-golem, non-berserk monster would never see a non-golem monster as a potential target in the new code, even when `MinionsAbout` is true.

**Verdict: YES.**

---

## 12. `UpdateEnemy` — `MinionsAbout` reset timing

**Lines:** 369–373 (set `MinionsAbout = false` then check for golems) and 381 (reset to true)

**YES.** The original has no such flag. The new code sets `MinionsAbout = false` at line 369, then sets it to `true` at line 372 only if a golem exists. After the monster processing loop, it resets to `true` at line 381. Any code path that calls `UpdateEnemy` outside of `ProcessMonsters` (e.g., during spell effects or player actions) will see `MinionsAbout = true` and behave normally. But during `ProcessMonsters`, non-golem monsters are affected. This is a behavioural change from the original.

**Verdict: YES** (same root cause as 11).

---

## 13. Path reconstruction — direction encoding

**Lines:** 234–235 (new: `PathDirs[PathTiles[x][y] - 1]` then `GetPathDirection({0,0}, {d.deltaX, d.deltaY})`) vs. 137 (original: `GetPathDirection(it->second.prev, cur)`)

**NO.** The original calls `GetPathDirection(prev, cur)` which computes the direction from `prev` to `cur`. The new code stores the direction index directly in `PathTiles` (line 324: `tile = dir + 1`), then looks up `PathDirs[dir]` to get the displacement and calls `GetPathDirection({0,0}, {d.deltaX, d.deltaY})`. Since `GetPathDirection` computes the direction from one point to another, and the displacement `d` is the same as `cur - prev`, the result is the same direction. The `GetPathDirection({0,0}, {d.deltaX, d.deltaY})` call is equivalent to `GetPathDirection(prev, cur)` because the relative displacement is identical.

**Verdict: NO.**

---

## 14. Path reconstruction — traversal via `PathCosts[x][y] != 0`

**Lines:** 228 (`while (PathCosts[x][y] != 0)`) vs. 131 (original: `if (it->second.g == 0) break`)

**NO.** The original breaks when `g == 0` (the start node). The new code breaks when `PathCosts[x][y] == 0`. Since `PathCosts[start.x][start.y]` is set to 0 at line 213, and all other tiles have `g > 0` (they were reached by taking at least one step), the termination condition is equivalent.

**Verdict: NO.**

---

## Summary of YES items

1. **Start equals destination / coordinates ≥ GridSize** (line 153): new bounds check can return 0 where the original would search.
2. **Destination not walkable, no free neighbour** (lines 157–169): new early-out returns 0 where the original would search and potentially find a path via the special destination rule.
3. **Full bucket** (lines 319–322): new code can reject revisits to tiles that were previously `TileFree`, where the original would update them in-place without a capacity check.
4. **Columns cleared vs. farthest tile reachable** (lines 172–177): `PathCosts` is never cleared, and tiles outside the cleared `PathTiles` columns retain stale state from previous calls.
5. **UpdateEnemy with golems/berserk** (lines 355–361): non-golem, non-berserk monsters skip the inner target-search loop entirely when `MinionsAbout` is false, and also skip non-golem targets even when it is true.
6. **MinionsAbout reset timing** (lines 369–381): same root cause as 5; the flag changes `UpdateEnemy` behaviour during `ProcessMonsters`.