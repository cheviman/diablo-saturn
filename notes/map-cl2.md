## Function

`Cl2ToClx` (line 15): Converts a CL2 cel file into CLX format. Reads raw CL2 data (group offsets, frame offsets, and control-byte pixel data). Writes a `std::vector<uint8_t>` in CLX format (group headers, frame headers, encoded pixel runs) and returns the number of groups (or 0 if single-group).

## Constants fixing a size in pixels or tiles

- Line 32: `pixels.reserve(4096)` — transient buffer capacity of 4096 pixels (bytes).
- Line 60: `ClxFrameHeaderSize` — the fixed byte size of a CLX frame header (written at line 61 as the header length field).

## CL2 file format, byte by byte

### Group header (at the top of the file, or at each group's offset)

| Bytes | Field |
|-------|-------|
| 4 | `numFrames` — number of frames in this group (LE32) |
| 4 × N | Frame offsets — for frames 1..N, the byte offset from the start of the group header to the beginning of each frame's data (LE32 each) |
| 4 | File size — the total size of the CL2 file in bytes (LE32); used as a sentinel to distinguish single-group from multi-group files |

For a multi-group file the top-level layout is: a list of `numGroups` LE32 values giving the byte offset of each group header from the start of the file.

### Frame header (at each frame offset)

| Bytes | Field |
|-------|-------|
| 2 | `headerSize` — the size of this frame header in bytes (LE16); pixel data begins immediately after |

### Control byte stream (after the frame header)

The pixel data is a sequence of control bytes interleaved with pixel data. Each control byte is interpreted by its high bits:

1. **Transparent run** (`IsClxOpaque(control)` is false): the low 7 bits of the control byte give the run length in pixels. The run is entirely transparent (no pixel data follows).

2. **Opaque fill** (`IsClxOpaqueFill(control)` is true): the low 7 bits give the run width in pixels. One additional byte follows: the fill color. All pixels in the run are that color.

3. **Opaque pixels** (all other values): the low 7 bits give the run width in pixels. That many bytes follow, each being a pixel's palette index (color value).

After each scanline, if `remainingWidth` is still non-zero (the line was not fully covered by the runs decoded so far), a skip is computed: the decoder determines how many whole lines to skip and the remaining horizontal offset, accounting for the frame width. Transparent runs may continue across line boundaries; opaque runs are always terminated at the end of a line.