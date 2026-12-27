**1. Line 385 — `_cell_write` writes past `RING_VRAM` (out-of-bounds VRAM write)**

`RING_CELLS_Y = 88` (odd), so `y % RING_CELLS_Y` can reach 87. The cell index `(87 * 88 + 87) * 64 = 492,032` exceeds the 458,752-byte A0/A1 bank, writing into the B0 name-map area. Triggered on the first field when `_row = 0` and `_ring_row(0)` is called (line 1020 → 447 → 420).

**Fix:** Allocate 88 rows of cells (61,952 bytes) for the ring CG data, or change `RING_ROWS` to an even value (e.g., 24) so `RING_CELLS_Y = 96` and the bank has slack.

---

**2. Lines 608, 672, 725 — unchecked `_scene` offsets read past DRAM cart**

`_scene->walk`, `_scene->floor`, `_scene->palettes`, `_scene->panel`, `_scene->lights`, `_scene->data`, `_scene->micros`, `_scene->grid`, `_scene->offsets` are used directly as byte offsets into `_scene` (allocated to `SCENE.BIN` size) or the DRAM cart. A corrupt or truncated file causes reads far past the allocation.

**Fix:** Validate each offset against the file size after loading:
```c
if (_scene->walk + _scene->steps * 2 > file_size) abort();
```

---

**3. Line 896 — `_falloff` loop: `level` can reach `LEVEL_DARK` (7) instead of staying ≤ 6**

When `(x*x)+(y*y) == 0` (centre), the while condition is always true and `level` increments to 7 (`LEVEL_DARK`). The comment says "level <= 8 d / R" but the code allows 7, making the centre tile fully dark.

**Fix:** Change the condition to `level < LEVEL_DARK - 1` (i.e., `< 7`) so the maximum is 6.

---

**4. Line 1050 — `vdp1_sync_draw_wait((uint16_t)count)` truncates the command count**

`count = _shown_count + 3` can reach `SHOWN_MAX + 3 = 27`. This fits in `uint16_t`, but the function's parameter semantics may expect the number of commands *minus* the header entries. If the API interprets the argument as "commands to wait for" starting from index 0, passing 27 when only 25 sprite commands exist reads past `_list`.

**Fix:** Verify the API contract; if it expects the total list length including the END command, 27 is correct. Otherwise subtract the 2 header commands.

---

**5. Lines 1003–1012 — `_actors[0].x`/`.y` desynchronised from `left`/`top` during sub-tile interpolation**

`_actor_place` sets `x = from[0]` and `left = (from[0] - from[1]) * 32 + ORIGIN_X`. Then `left` is advanced by a fractional part but `x` is not updated until `part > 0 && (dx+dy) > 0`. The light level lookup at line 645 uses the stale `actor->x`, and `_walls_cut` (line 585) uses `actor->x + actor->y` for the depth sum, which can be one tile behind the visual position.

**Fix:** Update `x` and `y` proportionally:
```c
_actors[0].x = (int16_t)(from[0] + dx * part / FIELDS_STEP);
_actors[0].y = (int16_t)(from[1] + dy * part / FIELDS_STEP);
```

---

**6. Line 137 — `_steps` values stored as `uint8_t` but cast to `int8_t` at line 937**

The array is declared `uint8_t` with values 255 (= −1 signed). The cast `(int8_t)_steps[direction][0]` is implementation-defined on SH-2 for values > 127. If the compiler treats `uint8_t` → `int8_t` as zero-extension rather than sign-extension, direction matching fails for all negative steps.

**Fix:** Declare the array as `int8_t`:
```c
static const int8_t _steps[8][2] = { ... };
```

---

**7. Line 863 — `vdp1_vram_partitions_set` second argument may overflow the VDP1 VRAM budget**

`SHOWN_MAX * 2 * SPRITE_ROOM = 24 * 2 * 6400 = 307,200` bytes for texture storage. Combined with `COMMANDS = 27` entries (27 × 16 = 432 bytes for the list), the total must fit within the VDP1's 512 KB VRAM partitioned by the first three arguments. If `plane_banks` already consumed VDP1 VRAM, this allocation fails silently.

**Fix:** Check the return value of `vdp1_vram_partitions_set` or verify `_characters` is non-zero after `vdp1_vram_partitions_get`.