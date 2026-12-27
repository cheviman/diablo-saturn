`GetSizeForThemeRoom` (line 50): Scans outward from an origin tile to find the largest rectangular floor area of at least `minSize` within `maxSize`, returning the dimensions or an empty optional. | Called per candidate tile during `DRLG_PlaceThemeRooms` (once per level generation, not per tick). Costly: two nested `while` loops scanning up to `maxSize` (typically ~10) in both axes with array lookups into `dungeon[][]`; no divides or floats.

`CreateThemeRoom` (line 97): Fills the dungeon grid for a theme room's border, interior, corners, and a random door/entrance based on the current level type. | Called once per theme room placed during level generation (not per tick). Costly: triple-nested loops over room area (up to ~10×10 = 100 tiles) with `FlipCoin()` calls; no divides or floats.

`IsFloor` (line 185): Checks whether a given world-tile point has a specific floor tile ID, with bounds checking. | Called per tile during flood-fill transparency (`FindTransparencyValues`), which runs during level generation. Costly: two integer divides (`(p.x - 16) / 2`, `(p.y - 16) / 2`) on the 28 MHz SH-2's slow 32-bit divider.

`FillTransparencyValues` (line 196): Marks a tile and its 8 neighbors as transparent by setting `dTransVal` to the current `TransVal`. | Called per tile visited during flood-fill (level generation). Costly: iterates an 8-element `Direction` array doing point arithmetic and array writes; no divides or floats.

`FindTransparencyValues` (line 220): Flood-fills all connected floor tiles (including diagonals) using a span-filling algorithm with an explicit stack. | Called once per unvisited floor region during level generation. Costly: `std::stack<Seed>` (each `Seed` is 16 bytes; stack grows dynamically via `std::vector<Seed>`) can grow to O(DMAXX×DMAXY) entries in the worst case (40×40 = 1600 tiles → up to ~25 KB); many array lookups via `isInside`/`set` lambdas; no divides or floats in the inner loop.

`InitGlobals` (line 294): Zeroes out all dungeon sub-grid arrays (`dFlags`, `dPlayer`, `dMonster`, `dCorpse`, `dItem`, `dObject`, `dSpecial`), sets default lighting, and resets position/room tracking globals. | Called once per level load (not per tick). Costly: seven `memset` calls over large static arrays (`dFlags` alone is MAXDUNX×MAXDUNY = 80×80 = 6400 bytes; total across all arrays is not shown but each is at least that size).

`GetLevelType` (line 327): Maps a level number to its dungeon type enum via a chain of comparisons. | Called once per level load (not per tick). Costly: nothing; trivial comparisons.

`CreateDungeon` (line 347): Top-level dungeon creation dispatcher: calls `InitGlobals`, then delegates to the appropriate level generator, then calls `Make_SetPC`. | Called once per level load (not per tick). Costly: delegates to level-specific generators (not shown in this file); calls `Make_SetPC` which is O(area).

`DRLG_InitTrans` (line 376): Resets the transparency grid to zero and initializes `TransVal` to 1. | Called once per level load (not per tick). Costly: `memset` over `dTransVal` (size not shown but at least MAXDUNX×MAXDUNY = 6400 bytes).

`DRLG_RectTrans` (line 383): Fills a rectangular region of `dTransVal` with the current `TransVal`, then increments `TransVal`. | Called per theme room placement and per rectangular transparency region (level generation). Costly: nested loops over the rectangle area with array writes; no divides or floats.

`DRLG_MRectTrans` (line 397, first overload): Converts a mega-tile rectangle to world-tile coordinates and delegates to `DRLG_RectTrans`. | Called per theme room placement (level generation). Costly: arithmetic (`* 2 - 1`); no divides or floats.

`DRLG_MRectTrans` (line 402, second overload): Converts two origin/extent points to a rectangle and delegates to the first overload. | Called per theme room placement (level generation). Costly: trivial arithmetic.

`DRLG_CopyTrans` (line 407): Copies a single transparency value from one grid position to another. | Called per transparency copy operation (level generation). Costly: nothing; single array read and write.

`LoadTransparency` (line 412): Reads the transparency layer from a dungeon data buffer and populates `dTransVal` with byte-swapped values offset by 16. | Called once per dungeon file load (not per tick). Costly: nested loops over the full dungeon tile grid (up to 80×80 = 6400 iterations) with `Swap16LE` and pointer increment; no divides or floats.

`LoadDungeonBase` (line 431): Loads a dungeon from a file: initializes globals, fills with dirt, reads tile data, loads transparency, then sets up monsters and objects. | Called once per dungeon file load (not per tick). Costly: `LoadFileInMem` (I/O, not shown), `memset` over `dungeon`, `PlaceDunTiles` (O(tiles)), `LoadTransparency` (O(tiles)), `SetMapMonsters`/`SetMapObjects` (not shown).

`Make_SetPC` (line 448): Marks a rectangular region in `dFlags` as `Populated` at world-tile scale. | Called once per set-piece placement and once at end of `CreateDungeon`. Costly: nested loops over the area (up to ~80×80 in worst case) with array writes; no divides or floats.

`PlaceMiniSet` (line 460): Attempts to place a miniset at a random position, scanning forward with wrapping, checking bounds and miniset match. | Called per miniset placement attempt (level generation). Costly: outer loop runs up to `tries` times; each iteration calls `miniset.matches()` and `SetPieceRoom.contains()` (not shown); no divides or floats in this function.

`PlaceDunTiles` (line 504): Reads tile IDs from a dungeon data buffer and writes them into the `dungeon` grid, applying a fallback floor ID for empty tiles. | Called once per dungeon file load (not per tick). Costly: nested loops over the full dungeon tile grid (up to 80×80 = 6400 iterations) with `Swap16LE` and array writes; no divides or floats.

`DRLG_PlaceThemeRooms` (line 523): Iterates over all dungeon tiles, probabilistically placing theme rooms by finding available space, optionally randomizing size, recording position, setting transparency, and creating the room. | Called once per level generation. Costly: outer double loop over DMAXX×DMAXY (40×40 = 1600 tiles); for each candidate calls `FlipCoin(freq)`, `GetSizeForThemeRoom` (nested loops up to ~10×10), `DRLG_RectTrans`/`DRLG_MRectTrans`, and `CreateThemeRoom` (nested loops up to ~10×10); `rndSize` path calls `GenerateRnd` (not shown) multiple times; no divides or floats in this function directly.

`DRLG_HoldThemeRooms` (line 561): Marks all world-tile positions within each placed theme room as `Populated` in `dFlags`. | Called once per level generation. Costly: triple-nested loops over all theme rooms and their tiles (up to ~1600 tiles total across all rooms) with four `dFlags` writes per tile; no divides or floats.

`GetDunSize` (line 577): Reads the width and height from the first two `uint16_t` entries of a dungeon data buffer, byte-swapping them. | Called once per dungeon data access (not per tick). Costly: two `Swap16LE` calls; no divides or floats.

`DRLG_LPass3` (line 582): Fills `dPiece` with mega-tile data: first a default fill for the entire grid, then overwrites the region corresponding to the dungeon tiles using per-tile micro-tile lookups. | Called once per level generation (not per tick). Costly: the second loop iterates DMAXX×DMAXY (40×40 = 1600) with four `Swap16LE` calls and four `dPiece` writes per tile; the first loop iterates MAXDUNX×MAXDUNY/4 (80×80/4 = 1600) with four `dPiece` writes; no divides or floats.

`IsNearThemeRoom` (line 617): Checks whether a given world-tile position falls within the expanded bounding box of any existing theme room. | Called per candidate tile in `GetSizeForThemeRoom` during level generation. Costly: linear scan over `themeCount` entries (not shown, but bounded); no divides or floats.

`InitLevels` (line 627): Initializes Tristram town data and resets global level state to town defaults. | Called once at game startup (not per tick). Costly: `InitializeTristram()` (not shown); no divides or floats in this function.

`FloodTransparencyValues` (line 639): Iterates over all dungeon tiles at world-tile scale, triggering flood-fill for each unvisited floor tile matching `floorID`, incrementing `TransVal` per region. | Called once per level generation. Costly: outer double loop over DMAXX×DMAXY (1600 tiles); for each unvisited floor tile calls `FindTransparencyValues` (expensive flood-fill with stack); no divides or floats in this function directly.