`InitMonsterTRN` (line 172): Loads a .trn color-translation file and applies it to all animation sprites for a monster type; once per monster type at init; file I/O, loops over up to 6 anims, sprite pixel manipulation via ClxApplyTrans.

`GetNumAnims` (line 154): Returns 5 or 6 depending on whether monster has special anim; called many times per tick; trivial (one comparison).

`GetNumAnimsWithGraphics` (line 159): Counts anims that have graphics; called during gfx init only; loop up to 6 iterations.

`InitMonster` (line 195): Fully initializes a monster struct (HP, damage, AI, difficulty scaling); once per monster spawn; no divides, no floats, no big stack arrays; many field writes.

`CanPlaceMonster` (line 282): Checks if a tile is free for monster placement; called in placement loops; four array lookups, no loops.

`PlaceMonster` (line 292): Places a single monster at a position; once per placement; calls InitMonster, linear scan over ActiveMonsters for NAKRUL (up to MaxMonsters).

`PlaceGroup` (line 308): Places a group of monsters near a point; once per group placement; outer loop 10 tries, inner loop up to 100 tries with CanPlaceMonster checks; no divides.

`GetMonsterTypeIndex` (line 382): Linear scan of LevelMonsterTypes for a monster type; called during level init; loop up to LevelMonsterTypeCount.

`GetUniqueMonstPosition` (line 391): Finds a spawn position for a unique monster; once per unique; fallback path has do-while loop up to 1000 iterations with 6x6 inner scan (36 CanPlaceMonster calls each).

`PlaceUniqueMonst` (line 463): Places a unique monster and calls PrepareUniqueMonst; once per unique; no loops.

`ClearMVars` (line 475): Zeros monster vars and temp position; called per monster in ClrAllMonsters and M_StartStand; trivial.

`ClrAllMonsters` (line 483): Resets all monsters; once per level load; loop over MaxMonsters with ClearMVars + field writes + DiscardRandomValues.

`PlaceUniqueMonsters` (line 504): Iterates UniqueMonstersData to place quest uniques on current level; once per level load; loop over UniqueMonstersData.size().

`PlaceQuestMonsters` (line 531): Places quest-specific monsters (Butcher, Skeleton King, etc.); once per level load; file I/O for .dun files, multiple conditionals.

`LoadDiabMonsts` (line 613): Loads Diablo's four quadrant .dun files; once on level 16 load; file I/O, calls SetMapMonsters.

`DeleteMonster` (line 634): Removes a monster from the active list via swap; once per dead monster; linear scan over ActiveMonsters for MFLAG_TARGETS_MONSTER cleanup.

`NewMonsterAnim` (line 653): Sets a monster's animation to a new graphic/direction; called frequently (every mode change); no loops, no divides.

`StartMonsterGotHit` (line 661): Starts hit-recovery animation and repositions monster; called on hit; calls NewMonsterAnim, M_ClearSquares, occupyTile.

`IsRanged` (line 674): Checks if monster AI is ranged type; called in UpdateEnemy; trivial (4 comparisons).

`UpdateEnemy` (line 679): Finds nearest enemy (player or monster) for a monster; called per visible/inactive monster per tick; loops over Players.size() and ActiveMonsters (up to MaxMonsters); WalkingDistance calls (abs, max); no divides.

`AiDelay` (line 755): Sets monster to delay mode for N ticks; called from various AI functions; trivial.

`GetMonsterDirection` (line 772): Returns direction from monster to enemy; called frequently in AI; calls GetDirection (trivial arithmetic).

`StartSpecialStand` (line 777): Starts special stand animation; called from AI; calls NewMonsterAnim.

`WalkInDirection` (line 785): Initiates walking in a direction; called when monster moves; sets mode, position, calls NewMonsterAnim; no loops.

`StartAttack` (line 823): Starts melee attack animation; called from AI; calls NewMonsterAnim.

`StartRangedAttack` (line 832): Starts ranged attack; called from AI; calls NewMonsterAnim.

`StartRangedSpecialAttack` (line 843): Starts special ranged attack; called from AI; calls NewMonsterAnim.

`StartSpecialAttack` (line 858): Starts special melee attack; called from AI; calls NewMonsterAnim.

`StartEating` (line 867): Starts eating (scavenger) animation; called from ScavengerAi; calls NewMonsterAnim.

`DiabloDeath` (line 875): Handles Diablo's death sequence; once on Diablo death; loops over ActiveMonsters (up to MaxMonsters), calls NewMonsterAnim; float division for distance calculation; calls DoVision.

`SpawnLoot` (line 911): Drops items when a monster dies; once per monster death; file/quest checks, calls CreateTypeItem/SpawnItem etc.

`GetTeleportTile` (line 947): Finds a valid teleport destination near enemy; called on teleport; nested loop 3x2 (6 iterations) with IsTileAvailable checks.

`Teleport` (line 969): Teleports a monster to a new tile; called on teleport; calls M_ClearSquares, occupyTile, ChangeLightXY.

`IsHardHit` (line 987): Checks if damage is sufficient to trigger hit recovery; called on damage; one divide (`dam >> 6` is shift, not divide); switch on type.

`MonsterHitMonster` (line 1000): Applies damage from one monster to another; called on monster-vs-monster hit; calls M_StartHit.

`StartDeathFromMonster` (line 1009): Starts death animation for monster killed by another; calls MonsterDeath.

`StartFadein` (line 1018): Starts fade-in animation; called from AI; calls NewMonsterAnim.

`StartFadeout` (line 1031): Starts fade-out animation; called from AI; calls NewMonsterAnim.

`StartHeal` (line 1052): Starts heal procedure for gargoyle; called from GargoyleAi; one divide (`maxHitPoints / (16 * (GenerateRnd(5) + 4))`).

`SyncLightPosition` (line 1061): Updates light offset for walking monster; called per walking monster per tick; calls CalculateWalkingOffset, ChangeLightOffset.

`MonsterIdle` (line 1070): Handles idle state (stand/walk anim, update enemy on last frame); called per standing monster per tick; calls UpdateEnemy on last frame; trivial otherwise.

`MonsterWalk` (line 1087): Advances walking animation, updates tile position on completion; called per walking monster per tick; calls M_StartStand on completion; no divides.

`MonsterAttackMonster` (line 1112): Processes a monster attacking another monster; called during attack frame; calls ApplyMonsterDamage, MonsterHitMonster, StartDeathFromMonster; no divides (shifts only).

`CheckReflect` (line 1146): Processes reflect damage from player back to monster; called on reflect; one divide (by 100); calls ApplyMonsterDamage, M_StartKill/M_StartHit.

`GetMinHit` (line 1162): Returns minimum hit chance based on level; called per monster attack on player; trivial switch.

`MonsterAttackPlayer` (line 1176): Processes monster attacking a player; called during attack frame; many field reads/writes; one divide in block chance path; calls StartPlrHit, CheckReflect, ApplyMonsterDamage, ApplyPlrDamage.

`MonsterAttackEnemy` (line 1263): Dispatches attack to monster or player target; called from MonsterAttack; trivial dispatch.

`MonsterAttack` (line 1273): Processes melee attack frame logic; called per attacking monster per tick; calls MonsterAttackEnemy, PlayEffect; multiple frame-number checks.

`MonsterRangedAttack` (line 1300): Processes ranged attack frame; called per ranged-attacking monster per tick; calls AddMissile (up to 3 for ChargedBolt).

`MonsterRangedSpecialAttack` (line 1331): Processes special ranged attack; called per monster per tick; calls AddMissile.

`MonsterSpecialAttack` (line 1364): Processes special melee attack; called per monster per tick; calls MonsterAttackEnemy.

`MonsterFadein` (line 1378): Processes fade-in frame; called per fading monster per tick; trivial.

`MonsterFadeout` (line 1391): Processes fade-out frame; called per fading monster per tick; trivial.

`MonsterHeal` (line 1414): Processes heal frame for gargoyle; called per healing monster per tick; trivial.

`MonsterTalk` (line 1429): Handles monster dialogue and quest state changes; called on talk completion; quest logic, NetSendCmdQuest calls.

`MonsterGotHit` (line 1472): Processes hit-recovery animation end; called per hit-recovering monster per tick; trivial.

`ReleaseMinions` (line 1483): Clears leader relation for all leashed minions of a leader; called on leader death; loop over ActiveMonsters.

`ShrinkLeaderPacksize` (line 1493): Decrements leader's pack size; called on minion death; trivial.

`MonsterDeath` (line 1500): Handles death animation tick; called per dying monster per tick; for Diablo, adjusts ViewPosition; for others, adds corpse, marks invalid; no divides.

`MonsterSpecialStand` (line 1532): Processes special stand animation; called per monster per tick; calls PlayEffect on specific frame.

`MonsterDelay` (line 1545): Processes delay countdown; called per delaying monster per tick; calls M_StartStand when done.

`MonsterPetrified` (line 1563): Handles petrified monster (clears if dead); called per petrified monster per tick; trivial.

`GetRandomSkeletonTypeIndex` (line 1572): Picks random skeleton type from level types; called when spawning skeletons; loop over LevelMonsterTypeCount.

`AddSkeleton` (line 1590): Adds a random skeleton monster; called from LeoricAi and PreSpawnSkeleton; calls GetRandomSkeletonTypeIndex, AddMonster.

`LineClear` (line 1599): Bresenham line-of-sight check with callback; called from multiple AI functions; loop up to ~80 steps (dx+dy); callback call per step; no divides.

`IsLineNotSolid` (line 1673): Wrapper for LineClear with IsTileNotSolid; called from AI; delegates to LineClear.

`FollowTheLeader` (line 1678): Syncs minion activeForTicks with leader; called per minion per tick; trivial.

`GroupUnity` (line 1700): Manages leash/separation between leader and minion; called per leashed monster per tick; calls IsLineNotSolid (LineClear loop).

`RandomWalk` (line 1735): Attempts random directional walk with coin flips; called frequently from AI; up to 6 DirOK checks + Walk; no divides.

`RandomWalk2` (line 1758): Simpler random walk variant; called from SnakeAi; up to 3 DirOK checks + Walk.

`IsTileSafe` (line 1779): Checks if tile has fire/lightning walls the monster fears; called from pathfinding; trivial.

`IsTileAvailable` (line 1794): Checks tile has no player/monster and is walkable; called frequently in AI/pathfinding; trivial.

`IsTileAccessible` (line 1808): Like IsTileAvailable but allows door opening and checks safety; called from AiPlanWalk; trivial.

`AiPlanWalk` (line 1819): Pathfinds toward enemy using FindPath; called from AiPlanPath; calls FindPath (A* or similar, with MaxPathLengthMonsters stack array of 100 bytes), then RandomWalk.

`Turn` (line 1834): Returns left or right of a direction; called from RoundWalk; trivial.

`RoundWalk` (line 1839): Attempts walk with 90/45 degree turns; called from multiple AI functions; up to 4 Walk calls.

`AiPlanPath` (line 1864): Plans path toward enemy with line-clear check; called per monster per tick; calls LineClear (up to ~80 step loop), AiPlanWalk.

`AiAvoidance` (line 1897): Melee AI with movement/attack decisions; called per melee monster per tick; calls RoundWalk, RandomWalk, MonstCheckDoors, StartAttack, StartSpecialAttack; GenerateRnd calls.

`GetMissileType` (line 1944): Maps AI ID to missile type; called from ranged AI; trivial switch.

`AiRanged` (line 1980): Ranged AI logic; called per ranged monster per tick; calls LineClearMovingMissile, StartRangedAttack/StartRangedSpecialAttack, RandomWalk.

`AiRangedAvoidance` (line 2017): Ranged AI with movement/attack; called per ranged monster per tick; calls LineClearMovingMissile, StartRangedSpecialAttack, RoundWalk, RandomWalk; multiple GenerateRnd.

`ZombieAi` (line 2073): Simple AI for zombies; called per zombie per tick; calls Walk, RandomWalk, StartAttack; GenerateRnd.

`OverlordAi` (line 2103): AI for fat monsters; called per overlord per tick; calls RandomWalk, StartAttack, StartSpecialAttack; GenerateRnd.

`SkeletonAi` (line 2128): AI for skeletons; called per skeleton per tick; calls RandomWalk, AiDelay, StartAttack; GenerateRnd.

`SkeletonBowAi` (line 2153): AI for ranged skeletons; called per skeleton per tick; calls Walk, StartRangedAttack, LineClearMovingMissile; GenerateRnd.

`ScavengerFindCorpse` (line 2184): Searches for nearby corpse; called from ScavengerAi; nested loop 9x9 (81 iterations) with InDungeonBounds, dCorpse check, IsLineNotSolid.

`ScavengerAi` (line 2206): AI for scavengers (heal from corpses); called per scavenger per tick; calls ScavengerFindCorpse, SkeletonAi, StartEating; no divides.

`RhinoAi` (line 2260): AI for charging monsters; called per rhino per tick; calls LineClear (callback loop), AddMissile, RoundWalk, RandomWalk, AiDelay; GenerateRnd.

`FallenAi` (line 2318): AI for fallen (with retreat/rally); called per fallen per tick; calls SkeletonAi, RandomWalk, StartAttack, StartSpecialStand; nested loop for rally (rad up to ~8, so up to 17x17=289 iterations).

`LeoricAi` (line 2378): AI for Skeleton King; called per Leoric per tick; calls LineClearMissile, SpawnMonster, RandomWalk, AiDelay, RoundWalk; GenerateRnd.

`BatAi` (line 2436): AI for bats (with retreat and charge); called per bat per tick; calls AddMissile, Walk, RandomWalk, StartAttack; GenerateRnd.

`GargoyleAi` (line 2484): AI for gargoyles (heal/retreat); called per gargoyle per tick; calls UpdateEnemy, RandomWalk, StartHeal, AiAvoidance.

`ButcherAi` (line 2513): Simple aggressive AI; called per butcher per tick; calls RandomWalk, StartAttack.

`SneakAi` (line 2530): AI for invisible monsters (fade in/out); called per sneak per tick; calls StartFadein, StartFadeout, RandomWalk, StartAttack; GenerateRnd.

`GharbadAi` (line 2582): AI for Gharbad (quest + combat); called per Gharbad per tick; calls AiAvoidance; quest state checks.

`SnotSpilAi` (line 2634): AI for Snotspill (quest + combat); called per Snotspill per tick; calls FallenAi; quest state checks.

`SnakeAi` (line 2673): AI for snakes (charge + spiral movement); called per snake per tick; calls LineClear, AddMissile, Walk, RandomWalk2, AiDelay, StartAttack; GenerateRnd.

`CounselorAi` (line 2728): AI for ranged casters (fade, retreat, missile); called per counselor per tick; calls LineClearMovingMissile, StartRangedAttack, StartFadein, StartFadeout, RoundWalk, AiDelay; AddMissile; GenerateRnd.

`ZharAi` (line 2790): AI for Zhar (quest + CounselorAi); called per Zhar per tick; calls CounselorAi; quest state checks.

`MegaAi` (line 2822): AI for mega monsters; called per mega per tick; calls SkeletonAi, LineClearMissile, StartRangedSpecialAttack, RoundWalk, RandomWalk, StartAttack, AiDelay; GenerateRnd.

`LazarusAi` (line 2883): AI for Lazarus (quest + CounselorAi); called per Lazarus per tick; calls CounselorAi; quest state checks; ObjChangeMap.

`LazarusMinionAi` (line 2932): AI for Lazarus's succubi; called per minion per tick;