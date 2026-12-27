## Bug 1 — `_ring_move` / `_part_draw`: off-by-one in ring wrap-around leaves one column/row of the view undrawn

**Line 450–451** (`_ring_move`):
```c
_column = right ? column : (column - 1);
_row    = below ? row    : (row - 1);
```
The ring spans `_column … _column + RING_COLUMNS - 1` (22 entries). When the camera moves **left**, `column` is the leftmost visible column and `_column = column - 1`, so the rightmost visible column `column + 21` maps to ring slot `(column + 21) % 22`, which is **one slot past** the last stored slot `(column - 1 + 21) % 22`. The part is never tested or drawn.

**Exact values that fail:** `RING_COLUMNS = 22`. Any field where `_camera_x` decreases by ≥ 32 (one `BLOCK_WIDTH`) causes the rightmost visible column to be skipped. Same for `_camera_y` decreasing by ≥ 16 (`STRIP_HEIGHT`) with `RING_ROWS = 22`.

**Fix:** When moving left (or up), advance `_column` (or `_row`) by one more so the ring still covers 22 columns starting from the column *before* the leftmost visible one:
```c
_column = right ? column : (column - 1);
_row    = below ? row    : (row - 1);
/* After the loops, or: widen the ring by one when not moving right/below. */
```
Or, equivalently, keep `_column` always equal to the leftmost visible column and let the 22-wide ring cover 21 ahead plus the current one (which is what happens when moving right). The simplest fix is to **always** use `_column = column` and `_row = row`, removing the −1, and accept that the 22-wide ring has one column of slack on the left instead of the right (the leftmost visible column is then the first in the ring, not the last).

---

## Bug 2 — `_ring_move` / `_part_draw`: ring VRAM written without cache flush; VDP2 reads stale data

**Lines 413, 429** (`_cell_write` called from `_part_draw`):
```c
volatile uint32_t *to = (volatile uint32_t *)(RING_VRAM + ...);
...
*to++ = ((const uint32_t *)from)[0];
```
`RING_VRAM` is `VDP2_VRAM_ADDR(0, 0)` — SH-2 address space. The SH-2's write-through cache does **not** push writes to VDP2 VRAM through to the bus on every store; they can sit in the write buffer. The VDP2 can scan a cell that was just written and see the old contents.

**Exact values that fail:** Every call to `_part_draw` that produces a visible part. The VDP2 reads 88 × 44 × 64 = 245 760 bytes of cell data per frame; any cell written in the same frame as it is scanned races.

**Fix:** Add a cache flush after the batch of parts is drawn, before the VDP2 fetches them. In `_ring_move`, after the loop:
```c
if (drawn != 0) {
    cpu_cache_purge();
}
```
Or, if only VDP2 VRAM is affected, use uncached addresses (`| UNCACHED`) for the `RING_VRAM` pointer in `_cell_write`.

---

## Bug 3 — `_draws_slave`: slave reads master-written sprite data through a stale cache

**Lines 682–685** (`_draws_slave`):
```c
cpu_cache_purge();
for (uint32_t i = 1; i < _draw_count; i += 2) {
    _draw_make(&_draws[i], _pictures[1], false);
}
```
`_draw_make` reads `draw->animation`, `draw->frame`, and `draw->table` — all pointers into data the **master** CPU wrote (`_animations` from DRAM cart, `_lights` from LWRAM, `_draws[]` from master's stack). The `cpu_cache_purge()` at line 682 flushes the slave's dirty lines, but does **not invalidate** the slave's clean-but-stale lines. If the slave previously read any of these regions (e.g. during a prior field's `_draws_slave` call), it can see the old contents.

**Exact values that fail:** Any field after the first where the master updated `_lights` (via `_light_move`) or where `_animations` data changed. The slave's stale cache returns the previous light table or animation bytes.

**Fix:** Replace `cpu_cache_purge()` with a full cache clear (invalidate + purge), or add an explicit invalidation call before the purge:
```c
cpu_cache_clear();   /* or whatever the platform provides for invalidate */
```

---

## Bug 4 — `_ring_move` / `_part_draw`: ring name VRAM written without cache flush; VDP2 reads stale palette indices

**Lines 386–403** (`_names_write` called from `_part_draw`):
```c
volatile uint32_t *name = &names[(y * PAGE_CELLS) + left];
...
*name++ = ((which == CORNER_NONE) ? own : corners[which]) + number;
```
`NAMES_VRAM` is `VDP2_VRAM_ADDR(2, 0)` — same SH-2 write-buffer problem as Bug 2, but for the cell-name plane. The VDP2 can scan a cell whose name (palette index + cell number) was just written and read the old name, showing the wrong palette or wrong cell graphics for one frame.

**Exact values that fail:** Same as Bug 2 — every visible part drawn in a field. The fix is the same: flush the cache after writing ring data, or use uncached addresses for `NAMES_VRAM`.

---

## `_draw_add` — right

Computes `draw_x`, `draw_y`, `w`, `h` from the frame and animation; indexes `_draws[_draw_count++]` within `SHOWN_MAX`; alternates `side` for double-buffering. No bug found.

## `_actors_update` — right

Slot allocation, visibility test, animation phase, and insertion sort by `(x+y)` are all correct. The sort is stable and places back-to-front. No bug found.