`RotateRadius` (line 49): Rotates light cone parameters by 90° for the next quadrant pass; called 3× per `DoLighting` invocation (once per iteration of the outer loop except the last). Costly: three `int8_t` casts and conditional branches; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`SetLight` (line 67): Writes a light value to either `dPreLight` or `dLight` 2D array depending on `LoadingMapObjects`; called per lit tile inside `DoLighting`'s inner loops. Costly: two 2D array index computations (`dPreLight[x][y]` / `dLight[x][y]`); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`GetLight` (line 75): Reads a light value from `dPreLight` or `dLight` 2D array; called per candidate tile inside `DoLighting`'s inner loops. Costly: same two 2D array index lookups as `SetLight`; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`TileAllowsLight` (line 83): Returns whether a tile position is in bounds and does not block light; called per ray-cast point during vision. Costly: `InDungeonBounds` check and `TileHasAny` call (which may involve a lookup); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`DoVisionFlags` (line 90): Sets automap, explored, lit, and visible flags on a tile's `dFlags` entry; called per ray-cast tile during vision. Costly: several 2D array writes (`dFlags[x][y]`), conditional branches; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`DoUnLight` (line 104): Clears light in a square region around a position by copying from `dPreLight`; called once per invalid or changed light per tick in `ProcessLightList`. Costly: iterates over up to (2·(radius+2)+1)² tiles via `PointsInRectangle`, each doing two 2D array reads/writes (`dLight[x][y] = dPreLight[x][y]`); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`DoLighting` (line 117): Computes light falloff for a single light source across its radius using precomputed cone interpolation tables; called once per active light per tick in `ProcessLightList`. Costly: quadruple-nested loop (4 rotations × up to 15×15 inner iterations ≈ up to 900 tiles), each iteration performs three table lookups (`LightConeInterpolations`, `LightFalloffs`, `GetLight`), a `Rotate` computation, and a `SetLight` write; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`DoUnVision` (line 181): Clears Visible and Lit flags in a square region; called once per changed or deactivated vision per tick in `ProcessVisionList`. Costly: iterates over up to (2·(radius+2)+1)² tiles via `PointsInRectangle`, each doing a 2D array read-modify-write on `dFlags[x][y]`; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`DoVision` (line 194): Casts vision rays from a position and applies visibility, transparency, and light-passing callbacks to each ray point; called once per active player vision per tick in `ProcessVisionList`. Costly: ray-casting through the map with per-point function-pointer-like lambda calls (`markVisibleFn`, `markTransparentFn`, `passesLightFn`, `inBoundsFn`); no divides, no floats, no 64-bit, no large stack arrays.

`LoadTrns` (line 214): Loads three `.trn` palette-translation files into `InfravisionTable`, `StoneTable`, and `PauseTable` (each 256 bytes); called once at startup. Costly: three file-I/O calls; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ToggleLighting` (line 222): Toggles debug lighting on/off; when turning off, zeroes `dLight` (a large 2D array), and when turning on, copies `dPreLight` into `dLight` and re-applies player lights; called rarely (debug toggle). Costly: `memset`/`memcpy` over the full `dLight` array (size not shown in this file), plus a loop over all players calling `DoLighting`; no divides, no floats, no 64-bit, no indirect calls.

`InitLighting` (line 240): Resets all lighting/vision state: zeroes counters, fills `ActiveLights` with iota 0..MAXLIGHTS-1, clears `VisionActive` and `TransList`; called once at game initialization. Costly: `std::iota` over MAXLIGHTS elements (size not shown), two array clears; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`AddLight` (line 254): Registers a new light source and returns its index; called per light source creation per tick. Costly: trivial (a few assignments and an increment); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`AddUnLight` (line 276): Marks a light slot as invalid; called per light removal per tick. Costly: trivial (one flag set); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ChangeLightRadius` (line 290): Updates a light's radius and marks it changed; called per light radius change per tick. Costly: trivial (a few field assignments); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ChangeLightXY` (line 308): Updates a light's tile position and marks it changed; called per light position change per tick. Costly: trivial; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ChangeLightOffset` (line 326): Updates a light's sub-tile offset and marks it changed; called per light offset change per tick. Costly: trivial (includes an early-out equality check); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ChangeLight` (line 347): Updates a light's position and radius simultaneously and marks it changed; called per light position+radius change per tick. Costly: trivial; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ProcessLightList` (line 366): Processes all active lights: first pass removes old light, second pass compacts the active list and applies new lighting; called once per game tick. Costly: two loops over `ActiveLightCount` entries, the second calling `DoUnLight` and `DoLighting` per light (each of which has its own nested tile loops); `std::swap` for compaction; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`SavePreLighting` (line 400): Copies the current `dLight` array into `dPreLight`; called once per tick before light processing. Costly: `memcpy` over the full `dLight` array (size not shown in this file); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ActivateVision` (line 405): Registers a player's vision entry as active; called per player vision activation. Costly: trivial (a few field assignments); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ChangeVisionRadius` (line 417): Updates a player's vision radius and marks it changed; called per player vision radius change. Costly: trivial; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ChangeVisionXY` (line 427): Updates a player's vision position and marks it changed; called per player vision position change. Costly: trivial; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`ProcessVisionList` (line 437): Processes all active player visions: first pass removes old vision for changed/inactive players, second pass applies new vision rays; called once per game tick. Costly: two loops over all players, the second calling `DoVision` (which ray-casts the map) per active player; clears `TransList` each tick; no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.

`lighting_color_cycling` (line 477): Rotates entries 1–31 left by one in each `LightTables` sub-array to animate light color cycling; called once per tick. Costly: `std::rotate` over 31 elements per sub-array in `LightTables` (number of sub-arrays and element size not shown in this file); no divides, no floats, no 64-bit, no large stack arrays, no indirect calls.