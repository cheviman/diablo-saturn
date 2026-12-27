`setAnimation` (line 76): Sets a missile's animation type, frame data, delay, length, width, and count from the missile sprite data table. | not shown | table lookup, `static_cast`

`AddClassHealingBonus` (line 110): Computes healing HP bonus scaled by class attributes for a given spell. | not shown | `Fixed` `.whole()` conversion

`ScaleSpellEffect` (line 119): Scales a base value by repeatedly adding base/8 for each spell level. | not shown | loop up to `spellLevel` iterations with integer divide by 8

`GenerateRndSum` (line 128): Sums `iterations` random values each in `[0, range)`. | not shown | loop of `iterations` calls to `GenerateRnd`

`CheckBlock` (line 138): Returns true if any solid tile exists on the path from `from` to `to`. | not shown | loop stepping tile-by-tile via `GetDirection`, `TileHasAny` lookup per step

`FindClosest` (line 149): Finds the nearest monster within radius `rad` of `source` with clear line of sight. | not shown | `FindClosestValidPosition` spiral search; `CheckBlock` per candidate (tile-walk loop)

`Direction16Flip` (line 166): Mirrors a 16-direction value around a pivot. | not shown | `static_cast` to underlying int, modulo 16

`UpdateMissileVelocity` (line 173): Sets a missile's velocity vector toward a destination tile at a given pixel speed. | not shown | `worldToNormalScreen()` (fixed-point), multiply by `velocityInPixels`

`PutMissile` (line 191): Registers a missile in the dungeon flag grid; marks it for deletion if out of bounds. | once per missile per tick (called from process functions) | 2D array writes

`UpdateMissilePos` (line 213): Updates a missile's tile and pixel offset from its traveled vector; updates light offset. | once per moving missile per tick | `screenToMissile()`, `worldToScreen()`, `screenToLight()` conversions; `ChangeLightOffset` call

`MoveMissilePos` (line 233): Shifts a charging monster's missile south if the target tile is available. | per charging monster (Rhino) per tick | `IsTileAvailable` check, `worldToScreen()`

`ProjectileMonsterDamage` (line 260): Returns a random damage value from the source monster's min/max range. | per monster-fired missile creation | not shown

`ProjectileTrapDamage` (line 266): Returns trap damage as `currlevel + rnd(2*currlevel)`. | per trap-fired missile creation | not shown

`MonsterMHit` (line 271): Processes a player-to-monster missile hit: to-hit roll, damage, knockback, kill. | per monster hit by a player missile per tick | `RandomIntBetween`, `RandomIntLessThan`, `std::clamp`, `ApplyMonsterDamage`, `M_StartKill`, `M_StartHit`, `M_GetKnockback`, `HasAnyOf` checks

`Plr2PlrMHit` (line 347): Processes a player-to-player missile hit: to-hit, block, resist, damage. | per player hit by another player's missile per tick | `GenerateRnd`, `std::clamp`, `RandomIntBetween`, `NetSendCmdDamage`, `StartPlrBlock`, `StartPlrHit`

`RotateBlockedMissile` (line 450): Rotates a blocked missile's animation frame or frame group by ±1. | per blocked player hit | `PickRandomlyAmong`

`CheckCanHitOnlyWalking` (line 470): Checks if a missile can hit a target only when walking (position/future match). | per collision check with `onlyHitWalking` | not shown

`CheckMissileCol` (line 480): Central collision routine: checks monster hit, player hit, tile block, plays hit sound. | per missile per tick (via `MoveMissileAndCheckMissileCol` or direct) | `MonsterTrapHit`, `MonsterMHit`, `Plr2PlrMHit`, `PlayerMHit`, `IsMissileBlockedByTile`, `FindTileAtPosition`, `BreakObjectMissile`, `PlaySfxLoc`, `RotateBlockedMissile`

`MoveMissile` (line 553): Moves a missile along its velocity, stepping through intermediate tiles and calling `checkTile` for each. | per moving projectile per tick | loop over intermediate tiles (up to `possibleVisitTiles`); `abs()` on velocity; float division for `denominator`; `WalkingDistance`/`ManhattanDistance`; `checkTile` callback per tile

`MoveMissileAndCheckMissileCol` (line 637): Moves a missile and performs collision checks on each tile visited. | per moving projectile per tick | wraps `MoveMissile` with `CheckMissileCol` lambda; `dMonster`/`dPlayer` hash XOR

`AddRune` (line 668): Places a rune missile at the nearest valid position to `dst` within radius 9. | per rune spell cast | `LineClearMissile`; `FindClosestValidPosition` spiral search (up to radius 9); multiple tile checks per candidate

`CheckIfTrig` (line 700): Returns true if any trigger is within walking distance 2 of `position`. | per rune placement attempt | loop over `numtrigs` triggers, `WalkingDistance` per trigger

`GuardianTryFireAt` (line 709): Attempts to fire a firebolt from a guardian at a target monster. | per guardian per tick (every 16 ticks, up to 48 offsets × 4 symmetries) | `LineClearMovingMissile`, `AddMissile`, `ScaleSpellEffect`, `GenerateRnd`, `GetSpellLevel`

`CanPlaceWall` (line 736): Returns true if a wall can be placed at `position` (in bounds, not blocking missiles). | per wall segment placement | `TileHasAny`

`PlaceWall` (line 747): Creates a wall missile at a position. | per wall segment | `AddMissile` call

`TryGrowWall` (line 752): Attempts to place a wall and optionally a gap-filling wall segment. | per wall control tick per side | `CanPlaceWall`, `PlaceWall`, `UpdateMissilePos`, `worldToNormalScreen`

`MoveWallToNextPosition` (line 783): Returns the next position in a grow direction, or nullopt if out of bounds. | per wall control tick per side | not shown

`SyncPositionWithParent` (line 792): Copies offset and traveled vectors from parent missile. | per child missile creation | not shown

`SpawnLightning` (line 802): Moves a lightning-bow/control missile, spawning branching lightning bolts. | per lightning projectile per tick | `MoveMissile` with tile-check lambda; `AddMissile` per branch; `TileHasAny`

`TestRotateBlockedMissile` (line 852): Test wrapper for `RotateBlockedMissile`. | test only | not shown

`IsMissileBlockedByTile` (line 858): Returns true if a tile blocks missiles (out of bounds, block-missile property, or blocking object). | per tile collision check | `TileHasAny`, `FindObjectAtPosition`

`GetDamageAmt` (line 873): Returns the damage range `{min, max}` for a given spell and spell level. | per spell cast | large switch; `ScaleSpellEffect` (loop with divide); `AddClassHealingBonus`; `GenerateRndSum`

`GetDirection16` (line 987): Computes a 16-direction heading from `p1` to `p2` using absolute offsets and flips. | per directional missile setup | `abs()`, comparisons, `Direction16Flip` calls (up to 3)

`MonsterTrapHit` (line 1023): Processes a trap-to-monster hit: to-hit roll, damage, resist, kill/hit. | per trap hit on monster per tick | `GenerateRnd`, `RandomIntBetween`, `std::clamp`, `ApplyMonsterDamage`, `MonsterDeath`, `M_StartHit`

`PlayerMHit` (line 1061): Processes a monster/trap-to-player hit: to-hit, block, resist, damage, death. | per player hit per tick | `GenerateRnd`, `std::clamp`, `RandomIntBetween`, `ApplyPlrDamage`, `StartPlrBlock`, `StartPlrHit`, `MonsterReducePlayerAttribute`

`InitMissiles` (line 1204): Clears all missiles and dungeon missile flags; handles infravision/rage cleanup. | once per level load | double loop `MAXDUNX × MAXDUNY` to clear flags; iterates `Missiles` list for infravision/rage

`AddOpenNest` (line 1240): Spawns 4 big explosions at fixed nest coordinates. | once per nest destruction | 4 `AddMissile` calls

`AddRuneOfFire` (line 1250): Places a fire rune via `AddRune`. | per rune cast | `AddRune` (spiral search radius 9)

`AddRuneOfLight` (line 1255): Places a lightning wall rune with computed damage. | per rune cast | `AddRune`, `GenerateRndSum` (loop), `ScaleSpellEffect`

`AddRuneOfNova` (line 1263): Places a nova rune via `AddRune`. | per rune cast | `AddRune`

`AddRuneOfImmolation` (line 1268): Places an immolation rune via `AddRune`. | per rune cast | `AddRune`

`AddRuneOfStone` (line 1273): Places a stone curse rune via `AddRune`. | per rune cast | `AddRune`

`AddReflect` (line 1278): Adds reflection charges to the player. | per reflect spell cast | not shown

`AddBerserk` (line 1295): Makes the nearest valid monster go berserk (ally to player). | per berserk spell cast | `FindClosestValidPosition` spiral search (radius 5); multiple flag checks per candidate; `AddLight`

`AddHorkSpawn` (line 1346): Sets up a hork spawn missile with velocity and duration. | per hork spawn | `UpdateMissileVelocity`, `PutMissile`

`AddJester` (line 1354): Spawns a random spell missile from a jester effect. | per jester activation | `RandomIntLessThan`; `AddMissile` (recursive spell creation)

`AddStealPotions` (line 1392): Steals or transforms potions from nearby players' belt items. | per steal-potions effect | `Crawl(0,2)` loop; inner loop over `MaxBeltItems` per player; `FlipCoin`, `GenerateRnd`, `InitializeItem`, `PlaySfxLoc`

`AddStealMana` (line 1458): Drains all mana from the nearest player within radius 2. | per steal-mana effect | `FindClosestValidPosition` (radius 2); `CalcPlrInv`

`AddSpectralArrow` (line 1479): Sets up a spectral arrow with velocity bonus from class and item flags. | per spectral arrow shot | `HasAnyOf` checks (up to 4)

`AddWarp` (line 1507): Finds the nearest warp trigger and teleports the player there. | per warp spell cast | loop over `numtrigs`; `FindClosestValidPosition` (radius 5); `PosOkPlayer` per candidate

`AddLightningWall` (line 1582): Sets up a lightning wall missile with velocity, duration, and source position. | per lightning wall cast | `UpdateMissileVelocity`, `RandomIntBetween`

`AddBigExplosion` (line 1603): Sets up a big explosion with damage and area collision check. | per big explosion | `ScaleSpellEffect`; `PointsInRectangleColMajor` (1 tile); `CheckMissileCol`; `AddLight`

`AddImmolation` (line 1620): Sets up an immolation missile with velocity and light. | per immolation cast | `UpdateMissileVelocity`, `GetDirection16`, `AddLight`

`AddLightningBow` (line 1636): Sets up a lightning bow projectile with velocity and source tracking. | per lightning bow shot | `UpdateMissileVelocity`, `RandomIntBetween`

`AddMana` (line 1655): Restores mana to the player based on character level and spell level. | per mana potion pickup | loop over character level; loop over spell level; `Fixed26_6` arithmetic

`AddMagi` (line 1676): Fully restores player mana. | per magi effect | not shown

`AddRingOfFire` (line 1686): Sets up a ring of fire missile with start position and duration. | per ring of fire cast | not shown

`AddSearch` (line 1693): Sets up an infravision/search missile duration; merges duplicate searches. | per search spell cast | loop over `Missiles` list to merge duplicates

`AddChargedBoltBow` (line 1716): Sets up a charged bolt bow projectile. | per charged bolt bow shot | `GenerateRnd`, `RandomIntBetween`, `AddLight`, `UpdateMissileVelocity`

`AddElementalArrow` (line 1735): Sets up an elemental arrow with velocity based on class and item speed flags. | per elemental arrow shot | `UpdateMissileVelocity`, `GetDirection16`, `AddLight`, `HasAnyOf` checks

`AddArrow` (line 1772): Sets up a normal arrow with velocity based on class, item flags, and random velocity. | per arrow shot | `UpdateMissileVelocity`, `GetDirection16`, `RandomIntBetween`, `HasAnyOf` checks

`UpdateVileMissPos` (line 1806): Finds a valid player position near `dst` by scanning outward up to radius 50. | per vile missile position update | nested loop up to 100×100 = 10,000 iterations; `PosOkPlayer` per candidate

`AddPhasing` (line 1822): Teleports a player to a random valid position in a ring around their location. | per phasing spell cast | loop 13×13 = 169 positions; `PosOkPlayer` per candidate; `GenerateRnd`

`AddFirebolt` (line 1860): Sets up a firebolt projectile with velocity, light, and damage calculation. | per firebolt cast | `UpdateMissileVelocity`, `GetDirection16`, `AddLight`, `GenerateRnd`, `ProjectileMonsterDamage`/`ProjectileTrapDamage`

`AddMagmaBall` (line 1896): Sets up a magma ball projectile with offset traveled position. | per magma ball cast | `UpdateMissileVelocity`, `UpdateMissilePos`, `AddLight`, `ProjectileMonsterDamage`/`ProjectileTrapDamage`

`AddTeleport` (line 1924): Finds a valid teleport destination near `dst` and sets the missile position. | per teleport spell cast | `FindClosestValidPosition` (radius 5); `PosOkPlayer` per candidate

`AddNovaBall` (line 1944): Sets up a nova ball projectile with velocity and source position. | per nova ball creation | `UpdateMissileVelocity`, `RandomIntBetween`

`AddFireWall` (line 1954): Sets up a fire wall with damage, velocity, and duration based on spell level. | per fire wall cast | `GenerateRndSum`, `UpdateMissileVelocity`

`AddFireball` (line 1970): Sets up a fireball projectile with velocity, damage, and light. | per fireball cast | `UpdateMissileVelocity`, `GetDirection16`, `AddLight`, `GenerateRndSum`, `ScaleSpellEffect`

`AddLightningControl` (line 1992): Sets up a lightning control projectile. | per lightning control creation | `UpdateMissileVelocity`, `RandomIntBetween`

`AddLightning` (line 2001): Sets up a lightning bolt with duration and light at its position. | per lightning bolt creation | `SyncPositionWithParent`, `RandomIntBetween`, `AddLight`

`AddMissileExplosion` (line 2020): Creates an explosion missile synced to its parent's position; selects animation by monster type. | per projectile explosion | `AddMissile` (parent copy); switch on monster type

`AddWeaponExplosion` (line 2050): Creates a weapon explosion with area damage check. | per weapon explosion | `CheckMissileCol` on current tile; `setAnimation`

`AddTownPortal` (line 2066): Places a town portal at a valid position; handles multiplayer sync. | per town portal cast | `FindClosestValidPosition` (radius 5); loop over `Missiles` for duplicates; `NetSendCmdLocParam3`

`AddFlashBottom` (line 2118): Sets up the bottom half of a flash projectile with damage. | per flash cast | `GenerateRndSum`, `ScaleSpellEffect`

`AddFlashTop` (line 2138): Sets up the top half of a flash projectile with damage. | per flash cast | `GenerateRndSum`, `ScaleSpellEffect`

`AddManaShield` (line 2154): Activates the mana shield on the player. | per mana shield cast | `NetSendCmd`

`AddFlameWave` (line 2170): Sets up a flame wave projectile with damage and velocity. | per flame wave cast | `UpdateMissileVelocity`, `GenerateRnd`

`AddGuardian` (line 2181): Places a guardian at a valid position with duration and light. | per guardian cast | `FindClosestValidPosition` (radius 5); `LineClearMissile` per