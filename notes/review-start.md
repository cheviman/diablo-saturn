`ClearFloatingNumbers()` (line 395) — resets the floating combat-text display list.

`LoadGameLevelResetCursor()` (line 397) — resets the mouse cursor to the hand if it is on an entity cursor.

`NaKrulTomeSequence = 0` (line 399) — resets the Na-Krul tome sequence counter.

`SetRndSeedForDungeonLevel()` (line 398) — seeds the RNG from the dungeon level number.

`LoadGameLevelFirstFlagEntry()` (lines 415–417) — on first entry closes inventory, resets quest text flag, and initialises quest text, unique item flags, info box graphics, and help.

`LoadGameLevelStores()` (line 421) — sets up town stores or frees store memory.

`LoadGameLevelSyncPlayerEntry(lvldir)` (line 448) — marks dead players on the dungeon flags and syncs player positions.

`LoadGameLevelCalculateCursor()` (lines 476, 382–390) — resets `LastPlayerAction`, `sgbMouseDown`, item-label highlight, and `pcursmonst`, then re-checks cursor move.

`UnstuckChargers()` (line 460) — forces any charging monster back to Stand mode.

`InitStores()` (inside `LoadGameLevelFirstFlagEntry`, line 123) — initialises the store system.

`InitQuestText()` (inside `LoadGameLevelFirstFlagEntry`, line 119) — initialises quest text display state.

`InitInfoBoxGfx()` (inside `LoadGameLevelFirstFlagEntry`, line 120) — initialises the info box graphics state.

`InitHelp()` (inside `LoadGameLevelFirstFlagEntry`, line 121) — initialises the help panel state.

`InitMultiView()` (lines 351, 291) — initialises the multi-view (picture-in-picture) state.

`PlayDungMsgs()` (line 365) — sets the dungeon-level entry message state.

`ResyncQuests()` (line 370) — resynchronises quest state.

`InitLevelMonsters()` (line 435) — resets the active monster list before monsters are spawned.

`InitL1Triggers()` (line 534, mine only) — the driver adds L1-specific triggers not present on the original's dungeon path.

`Freeupstairs()` (line 535, mine only) — the driver frees upstairs data not freed on the original's dungeon path.