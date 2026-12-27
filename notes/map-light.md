## How light level is determined

**(a) Floor tile** — `DrawFloorTile` (line 687): `dLight[tilePosition.x][tilePosition.y]` indexes into `LightTables`.

**(b) Wall pieces stacked over a tile** — `DrawCell` (line 559), called from `DrawDungeon` (line 790): same `dLight[tilePosition.x][tilePosition.y]`, passed as `lightTableIndex`.

**(c) Monster, player, object, item** — all receive the same `lightTableIndex` derived from `dLight[tilePosition.x][tilePosition.y]` (line 790) passed down from `DrawDungeon`; each function then applies it via `ClxDrawLight` or a TRN variant depending on conditions (infraVision, unique monster, petrification, etc.).

## Draw order over the floor in a dungeon frame (`DrawDungeon`, lines 787–950)

1. **`DrawCell`** (line 792): the wall/floor micro-tiles composing the cell geometry itself.
2. **`DrawMissile`** (line 804, `pre=true`): background missiles (`_miPreFlag` set).
3. **Corpse drawing** (lines 807–817): dead monster corpse sprite.
4. **`DrawObject`** (line 824, `_oPreFlag`): background object.
5. **`DrawItem`** (line 827, `!_iPostDraw`): background ground item.
6. **`DrawDeadPlayer`** (line 831): dead player sprites on this tile.
7. **`DrawPlayer`** (line 866): living player sprite on this tile.
8. **`DrawMonsterHelper`** (line 903): monster sprite on this tile.
9. **`DrawMissile`** (line 907, `pre=false`): foreground missiles.
10. **`DrawObject`** (line 910, `!_oPreFlag`): foreground object.
11. **`DrawItem`** (line 913, `_iPostDraw`): foreground ground item.
12. **Special/arch overlay** (lines 916–949): `pSpecialCels` sprite for doors, arches, etc. (non-town) or delayed tree-leaves sprite (town).