**Functions:**

`ReencodeDungeonCelsLeftTriangleLower` (line 23): Decodes the bottom half of a left-triangle tile frame, stripping 2-byte zero padding between pixel runs and writing compacted pixel data. Reads from `src` (128 bytes of padded triangle data), writes to `dst` (128 bytes of compacted data).

`ReencodeDungeonCelsLeftTriangle` (line 39): Decodes a full left-triangle tile frame by calling the lower-half helper then continuing with the top half, stripping padding. Reads from `src` (256 bytes), writes to `dst` (256 bytes).

`ReencodeDungeonCelsRightTriangleLower` (line 60): Decodes the bottom half of a right-triangle tile frame, stripping 2-byte zero padding between pixel runs. Reads from `src` (128 bytes), writes to `dst` (128 bytes).

`ReencodeDungeonCelsRightTriangle` (line 75): Decodes a full right-triangle tile frame by calling the lower-half helper then continuing with the top half, stripping padding. Reads from `src` (256 bytes), writes to `dst` (256 bytes).

`ReencodeDungeonCelsLeftTrapezoid` (line 94): Decodes a left-trapezoid tile frame: lower triangle half plus a full-width 16-line block copied verbatim. Reads from `src` (256 bytes), writes to `dst` (256 bytes).

`ReencodeDungeonCelsRightTrapezoid` (line 101): Decodes a right-trapezoid tile frame: lower triangle half plus a full-width 16-line block copied verbatim. Reads from `src` (256 bytes), writes to `dst` (256 bytes).

`RenderTransparentSquare` (line 108): Decodes an RLE-compressed transparent square tile into a raw pixel surface, rendering bottom-to-top. Reads from `src` (RLE-encoded data), writes to `dst` (raw pixel buffer).

`ExtractFoliageLeftTriangle` (line 126): Extracts the foliage triangle pixels from the upper half of a surface into a compacted output, zeroing the source in-place. Reads from `src` (surface), writes to `dst` (extracted foliage).

`ExtractFoliageRightTriangle` (line 140): Extracts the foliage triangle pixels from the upper half of a surface (right-aligned) into a compacted output, zeroing the source in-place. Reads from `src` (surface), writes to `dst` (extracted foliage).

`ExtractFoliageTransparentSquare` (line 154): Extracts the foliage from the upper 16 lines of a surface into an RLE-encoded transparent-square format. Reads from `src` (surface), writes to `dst` (RLE-encoded output).

`ReencodeFloorWithFoliage` (line 189): Full pipeline for a floor tile: renders the transparent square, then extracts left or right foliage triangle and foliage transparent square into the output. Reads from `src` (source tile data), writes to `dst` (re-encoded tile data).

`GetReencodedSize` (line 202): Computes the total output buffer size for re-encoding all frames, including the header and offset table. Reads from `dungeonCels` (source data and offsets), writes only to the return value.

`ReencodeDungeonCels` (line 242): Main entry point: allocates a new buffer, re-encodes all dungeon CEL frames into compacted form, writes the header/offset table, and replaces the input buffer. Reads from `dungeonCels` (source), writes to `result` (new buffer).

`ComputeCelBlockAdjustments` (line 305): Computes the cumulative offset adjustments needed when frames are stored in a sparse (non-contiguous) block structure. Reads from `frames`, writes to the returned vector.

**Constants fixing a size in pixels or tiles:**

- Line 26: `8` — number of iterations in the lower triangle (8 rows of 2-byte steps = 16 lines)
- Line 43: `7` — number of iterations in the upper triangle (7 rows = 14 lines, completing 30 lines with the lower 2 lines from the bottom)
- Line 63: `8` — same as line 26
- Line 79: `7` — same as line 43
- Line 97: `16` — number of full-width lines in the trapezoid's rectangular portion
- Line 104: `16` — same as line 97
- Line 110: `2` — stride multiplier (pixels per row step in the transparent square renderer)
- Line 128: `31` down to `16` — row indices for the foliage left triangle (16 rows)
- Line 133: `15` down to `1` — row indices for the second half of the foliage left triangle (15 rows)
- Line 142: `31` down to `16` — row indices for the foliage right triangle (16 rows)
- Line 147: `15` down to `1` — row indices for the second half of the foliage right triangle (15 rows)
- Line 158: `16` — number of lines to skip (bottom half is always transparent)
- Line 159: `16` — number of lines to process (upper half)
- Line 191: `DunFrameWidth * DunFrameHeight` — size of the temporary surface buffer (tile dimensions in pixels)
- Line 192: `DunFrameWidth * (DunFrameHeight - 1)` — offset to the last line of the surface
- Line 224: `DunFrameWidth * DunFrameHeight` — size of a square tile frame in bytes
- Line 277: `DunFrameWidth * DunFrameHeight` — same as line 224