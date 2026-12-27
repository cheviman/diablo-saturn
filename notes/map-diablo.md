**List 1 — GameLogic() call order (called from game_loop, line 3606):**

1. ProcessInput() (line 1559): reads queued input, cursor movement, repeat actions; returns early if paused or menu active
2. ProcessPlayers() (line 1564): updates player state, movement, actions
3. ProcessMonsters() (line 1571): updates monster AI, movement, attacks (skipped in debug if invisible)
4. ProcessObjects() (line 1573): updates interactive objects (chests, doors, barrels)
5. ProcessMissiles() (line 1575): updates active missiles/spell projectiles
6. ProcessItems() (line 1577): updates item-on-ground state
7. ProcessLightList() (line 1578): updates light sources and radii
8. ProcessVisionList() (line 1579): updates visible tiles for each player
9. ProcessTowners() (line 1582): updates town NPC behaviour (town branch only)
10. ProcessItems() (line 1584): updates item-on-ground state (town branch)
11. ProcessMissiles() (line 1586): updates active missiles (town branch)
12. sound_update() (line 1596): plays pending sound effects
13. CheckTriggers() (line 1597): checks level trigger tiles
14. CheckQuests() (line 1598): checks quest state transitions
15. RedrawViewport() (line 1599): marks the visible viewport dirty for redraw
16. pfile_update(false) (line 1600): periodic hero file save
17. plrctrls_after_game_logic() (line 1602): controller post-logic actions

**List 2 — LoadGameLevel() initialisation order:**

1. ClearFloatingNumbers() (line 3511): clears QoL floating damage numbers
2. LoadGameLevelStopMusic() (line 3512): stops current music if level track differs
3. LoadGameLevelResetCursor() (line 3513): resets spell cursor to hand
4. SetRndSeedForDungeonLevel() (line 3514): seeds the LCG from dungeon seed
5. NaKrulTomeSequence = 0 (line 3515): resets Na Krul tome cutscene state
6. LoadTrns() (line 3519): loads the level's tile transformation palette
7. MakeLightTable() (line 3520): builds the light table for this level
8. LoadLevelSOLData() (line 3521): loads the .sol save data for this level
9. LoadLvlGFX() (line 3525): loads dungeon CEL, MegaTile, and special CEL assets
10. SetDungeonMicros() (line 3526): sets the microtile array from pDungeonCels
11. ClearClxDrawCache() (line 3527): clears the CLX sprite draw cache
12. LoadGameLevelFirstFlagEntry() (line 3532): on first entry only — inits inventory, unique item flags, quest text, info box, help, stores, automap
13. SetRndSeedForDungeonLevel() (line 3535): re-seeds RNG after first-flag init
14. LoadGameLevelStores() (line 3537): sets up town stores or frees dungeon store memory
15. LoadGameLevelStash() (line 3540): on first entry or load — loads stash contents
16. InitAutomap() (line 3545): initialises the automap for this level
17. InitLighting() (line 3548): initialises the lighting state (dungeon, non-load only)
18. InitLevelMonsters() (line 3551): initialises the monster level-type table
19. LoadGameLevelSetLevel() (line 3558) or LoadGameLevelStandardLevel() (line 3560): loads set map or standard dungeon/town — creates level geometry, objects, monsters, items, missiles, players
20. SyncPortals() (line 3563): synchronises portal state across players
21. LoadGameLevelSyncPlayerEntry() (line 3564): syncs player positions or marks dead-player tiles
22. InitMainPanel() (line 3570): on first flag only — initialises the main panel UI
23. UpdateMonsterLights() (line 3575): assigns and positions monster light sources
24. UnstuckChargers() (line 3576): resets charging monsters to stand
25. LoadGameLevelLightVision() (line 3578): resets dungeon light to pre-lighting, refreshes player light, runs light and vision lists
26. LoadGameLevelCrypt() (line 3581): on crypt level — loads cornerstone and syncs Na Krul room
27. ActivateVirtualGamepad() (line 3585): activates the virtual gamepad overlay (non-SDL1)
28. LoadGameLevelStartMusic() (line 3587): starts the level's music track
29. CompleteProgress() (line 3589): finishes the loading progress bar
30. MarkWalkabilityChanged() (line 3591): invalidates walkability grid
31. LoadGameLevelCalculateCursor() (line 3592): recalculates cursor target under mouse after level load