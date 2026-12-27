**Functions in order:**

`IsFloor` (line 118): Returns whether a tile is walkable; reads `TileProperties` flags; writes nothing.

`IsWall` (line 123): Returns whether a tile is solid or special; reads `dSpecial`, calls `IsFloor`; writes nothing.

`CouldMissileCollide` (line 136): Checks if a missile at the given tile could collide next tick; reads `dMonster`, `dPlayer`, tile properties; writes nothing.

`UpdateMissilePositionForRendering` (line 150): Computes the interpolated render position of a missile; reads `m.position.velocity`, `m.position.traveled`, `m.position.start`, `progress`; writes `m.position.tileForRendering`, `m.position.offsetForRendering`.

`UpdateMissileRendererData` (line 163): Sets up a missile's render position, backtracking if the interpolated position would be invalid; reads `m.position`, `m._mitype`, `ProgressToNextGameTick`; writes `m.position.tileForRendering`, `m.position.offsetForRendering`.

`UpdateMissilesRendererData` (line 205): Rebuilds the missile-to-tile map for the current frame; reads `Missiles`; writes `MissilesAtRenderingTile`.

`BlitCursor` (line 219): Copies a rectangular region from source to destination; reads `src`, dimensions; writes `dst`.

`UndrawCursor` (line 229): Restores the pixels that were covered by the cursor; reads `GetDrawnCursor()`, output buffer; writes `PrevCursorRect`, output buffer.

`ShouldShowCursor` (line 236): Determines whether the cursor should be visible; reads `ControlMode`, `pcurs`, `invflag`, `CharFlag`, `MyPlayer->_pStatPts`; writes nothing.

`ClxDrawLight` (line 256): Draws a CLX sprite with lighting applied; reads `lightTableIndex`, `LightTables`, output buffer; writes output buffer.

`ClxDrawLightBlended` (line 271): Draws a CLX sprite with lighting and alpha blending; reads `lightTableIndex`, `LightTables`, output buffer; writes output buffer.

`DrawCursor` (line 283): Saves the background behind the cursor and draws the cursor sprite; reads `GetDrawnCursor()`, `pcurs`, `MyPlayer->HoldItem`, `MousePosition`; writes `cursor.rect`, `cursor.behindBuffer`, output buffer.

`DrawMissilePrivate` (line 343): Renders a single missile sprite at the given buffer position; reads `missile` fields, `_miAnimData`; writes output buffer.

`DrawMissile` (line 366): Renders all missiles at a given tile; reads `MissilesAtRenderingTile`; writes output buffer.

`DrawMonster` (line 382): Renders a monster sprite with appropriate TRN/lighting; reads `monster` fields, `LightTables`, tile lighting; writes output buffer.

`DrawPlayerIconHelper` (line 411): Draws a player buff icon (Mana Shield or Reflect); reads `player` fields, `missileGraphicId` sprite data; writes output buffer.

`DrawPlayerIcons` (line 442): Draws all buff icons for a player; reads `player.pManaShield`, `player.wReflections`; writes output buffer.

`GetPlayerOutlineColor` (line 450): Returns the outline color for a player ID; reads `id`; writes nothing.

`DrawPlayer` (line 472): Renders a player sprite with lighting/outline; reads `player` fields, `MyPlayer`, `leveltype`, tile lighting; writes output buffer.

`DrawDeadPlayer` (line 507): Renders dead players on a tile; reads `Players`, `dFlags`; writes `dFlags`, output buffer.

`DrawObject` (line 528): Renders an object sprite with lighting; reads `objectToDraw` fields, `ObjectUnderCursor`; writes output buffer.

`DrawCell` (line 553): Renders the micro-tiles composing a dungeon cell; reads `dPiece`, `DPieceMicros`, `LightTables`, `dTransVal`, tile properties; writes output buffer.

`DrawFloorTile` (line 685): Renders the floor triangles of a tile; reads `dLight`, `dPiece`, `DPieceMicros`; writes output buffer.

`DrawItem` (line 720): Renders an item sprite with outline and lighting; reads `Items`, `pcursitem`, `AutoMapShowItems`; writes output buffer, item label queue.

`DrawMonsterHelper` (line 739): Renders a monster or town NPC at a tile; reads `dMonster`, `Towners`, `Monsters`, `pcursmonst`; writes output buffer.

`DrawDungeon` (line 787): Renders all content on a tile (cells, missiles, corpses, objects, items, players, monsters, specials); reads nearly all game state arrays; writes output buffer.

`DrawFloor` (line 961): Renders a grid of floor tiles; reads `IsFloor`, `dPiece`; writes output buffer.

`DrawTileContent` (line 998): Renders dungeon content (walls, objects, monsters, players) row-by-row; reads `dPiece`, `dSpecial`, tile properties; writes output buffer.

`DrawDirtTile` (line 1053): Renders an out-of-bounds tile by sampling a nearby in-bounds tile; reads `dPiece`, `dLight`; writes output buffer.

`DrawOOB` (line 1094): Renders out-of-bounds border tiles; reads `leveltype`, calls `DrawDirtTile`; writes output buffer.

`Zoom` (line 1127): Scales the viewport 2× by duplicating pixels; reads `out`, panel state; writes output buffer in-place.

`CalcFirstTilePosition` (line 1184): Computes the starting tile and pixel offset for rendering; reads `MyPlayer`, `tileOffset`, `tileShift`, panel state; writes `position`, `offset`.

`DrawGame` (line 1235): Orchestrates full dungeon rendering (floor, content, OOB, zoom); reads `tileColumns`, `tileRows`, `MyPlayer`, `LightTables`; writes output buffer.

`DrawView` (line 1319): Draws the entire game view including automap, UI panels, overlays; reads `ViewPosition`, `AutomapActive`, UI flags; writes output buffer.

`DrawGameSpeedIndicator` (line 1464): Draws the target tick-rate label above the panel; reads `sgGameInitInfo.nTickRate`; writes output buffer.

`DrawFPS` (line 1478): Displays the current FPS counter; reads `frameflag`, `gbActive`, `SDL_GetTicks()`; writes `lastFpsUpdateInMs`, `framesSinceLastUpdate`, `formatted`, output buffer.

`DoBlitScreen` (line 1508): Copies a rectangular region from the back buffer to the display; reads `area`, `srcRect`/`dstRect`; writes display surface.

`DrawMain` (line 1533): Selectively blits dirty screen regions to the display; reads `gbActive`, `dwHgt`, panel positions, redraw flags; writes display surface.

`OptionShowFPSChanged` (line 1582): Enables or disables frame counting when the option changes; reads `GetOptions().Graphics.showFPS`; writes `frameflag`.

`GetOffsetForWalking` (line 1593): Computes the pixel offset for a player walking in a given direction; reads `animationInfo`, `dir`, `cameraMode`; writes nothing (returns offset).

`ClearCursor` (line 1612): Resets the previous cursor rectangle; reads nothing; writes `PrevCursorRect`.

`ShiftGrid` (line 1617): Shifts a point by horizontal and vertical tile amounts; reads `horizontal`, `vertical`; writes `*offset`.

`RowsCoveredByPanel` (line 1623): Returns the number of tile rows hidden by the main panel; reads `GetMainPanel().size`, zoom option; writes nothing.

`CalcTileOffset` (line 1638): Computes the sub-tile pixel offset to center the viewport; reads `GetScreenWidth()`, `GetViewportHeight()`, zoom option; writes `*offsetX`, `*offsetY`.

`TilesInView` (line 1663): Computes the number of tile columns and rows visible; reads `GetScreenWidth()`, `GetViewportHeight()`, zoom option; writes `*rcolumns`, `*rrows`.

`CalcViewportGeometry` (line 1693): Computes all geometry constants for the rendering loop; reads `GetScreenWidth()`, `GetScreenHeight()`, zoom option, panel size; writes `tileShift`, `tileOffset`, `tileRows`, `tileColumns`.

`GetScreenPosition` (line 1740): Converts a tile coordinate to a screen pixel position; reads `ViewPosition`, `CalcFirstTilePosition`; writes nothing (returns position).

`ClearScreenBuffer` (line 1756): Fills the palette surface with black; reads `PalSurface`, `HeadlessMode`; writes `PalSurface`.

`ScrollView` (line 1766): Scrolls the view when the mouse is near the screen edge (debug only); reads `MousePosition`, `ViewPosition`, `dmaxPosition`, `dminPosition`; writes `ViewPosition`.

`EnableFrameCount` (line 1826): Starts FPS measurement; reads nothing; writes `frameflag`, `lastFpsUpdateInMs`.

`scrollrt_draw_game_screen` (line 1832): Draws only the cursor and minimal screen update for a non-game frame; reads `HeadlessMode`, `IsRedrawEverything()`; writes output buffer, display.

`DrawAndBlit` (line 1852): Main render loop entry: draws the full game view, panels, UI, then blits to screen; reads nearly all game state; writes output buffer, display.

---

**Constants that fix a size in pixels or tiles:**

| Constant | Value | Line |
|----------|-------|------|
| `TILE_WIDTH` | 96 px | used at lines 116, 645, 850, 863, 964, 976, 980, 984, 1015, 1033, 1040, 1044, 1048, 1169, 1201, 1247, 1347, 1354, 1355, 1360, 1630, 1647, 1648, 1650, 1655, 1668, 1669, 1705, 1709, 1714, 1718, 1730, 1735, 1736, 1737 |
| `TILE_HEIGHT` | 32 px | used at lines 645, 664, 701, 708, 850, 853, 856, 887, 890, 893, 944, 976, 980, 984, 1040, 1044, 1048, 1169, 1211, 1219, 1220, 1343, 1348, 1355, 1356, 1360, 1630, 1648, 1651, 1652, 1657, 1672, 1673, 1703, 1705, 1709, 1719, 1724, 1730, 1735, 1736 |
| `DunFrameWidth` | 96 px | line 116 |
| `DunFrameTriangleHeight` | 16 px | lines 701, 708 |
| `MicroTileLen` | 30 | lines 647, 1001, 1285 |
| `TILE_WIDTH * TILE_HEIGHT` | 3072 bytes (lightmap buffer) | lines 615, 927 |
| `TILE_WIDTH / 2` | 48 px | lines 850, 856, 887, 893, 980, 984, 1044, 1048, 1198, 1354, 1357, 1363, 1719, 1730, 1735 |
| `TILE_HEIGHT / 2` | 16 px | lines 850, 856, 887, 893, 976, 1040, 1220, 1343, 1355, 1358, 1364, 1703, 1730, 1735, 1736 |
| `TILE_HEIGHT / 4` | 8 px | line 1703 |
| `{ 0, 32 }` (MovingOffset South) | 32 px vertical | line 1597 |
| `{ -32, 16 }` (MovingOffset SouthWest) | 32 px horizontal, 16 px vertical | line 1597 |
| `{ -64, 0 }` (MovingOffset West) | 64 px horizontal | line 1597 |
| `{ -32, -16 }` (MovingOffset NorthWest) | 32 px horizontal, 16 px vertical | line 1597 |
| `{ 0, -32 }` (MovingOffset North) | 32 px vertical | line 1597 |
| `{ 32, -16 }` (MovingOffset NorthEast) | 32 px horizontal, 16 px vertical | line 1597 |
| `{ 64, 0 }` (MovingOffset East) | 64 px horizontal | line 1597 |
| `{ 32, 16 }` (MovingOffset SouthEast) | 32 px horizontal, 16 px vertical | line 1597 |
| `15` (FPS buffer size) | 15 bytes | line 1496 |
| `20` (scroll edge threshold) | 20 px | lines 1771, 1784, 1797, 1810 |
| `5` (extra OOB rows) | 5 rows | line 1096 |
| `16` (label height for game speed) | 16 px | line 1470 |
| `8` (FPS text position) | 8 px | line 1502 |
| `24` (game speed label offset) | 24 px | line 1470 |