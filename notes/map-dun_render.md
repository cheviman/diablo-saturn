## Functions

1. `GetTileDebugStr` (line 57): Maps a `TileType` enum to a short debug string and UI alignment flags. Reads `tile`. Writes return value only.
2. `GetTileDebugColor` (line 76): Maps a `TileType` to a palette index for debug coloring. Reads `tile`. Writes return value only.
3. `InitPrefix` (line 107): Computes the initial prefix width at a given y-line from the bottom for mask-based rendering. Reads `y`. Writes return value only.
4. `RenderLineOpaque<FullyDark>` (line 123): Fills `n` destination pixels with 0 (black). Reads `n`. Writes `dst[0..n-1]`.
5. `RenderLineOpaque<FullyLit>` (line 129): Copies `n` source pixels directly to destination. Reads `src[0..n-1]`, `n`. Writes `dst[0..n-1]`.
6. `RenderLineOpaque<PartiallyLit>` (line 139): Blits `n` pixels through a 16-color lookup table. Reads `src[0..n-1]`, `tbl`, `n`. Writes `dst[0..n-1]`.
7. `RenderLineOpaque<PerPixel>` (line 149): Blits `n` pixels through a per-pixel lightmap. Reads `src[0..n-1]`, `lightmap`, `n`. Writes `dst[0..n-1]`.
8. `RenderLineTransparent<FullyDark>` (line 163): Blends `n` destination pixels toward black. Reads `n`. Writes `dst[0..n-1]`.
9. `RenderLineTransparent<FullyLit>` (line 169): Alpha-blends `n` source pixels onto destination. Reads `src[0..n-1]`, `n`. Writes `dst[0..n-1]`.
10. `RenderLineTransparent<PartiallyLit>` (line 175): Alpha-blends `n` source pixels through a lookup table. Reads `src[0..n-1]`, `tbl`, `n`. Writes `dst[0..n-1]`.
11. `RenderLineTransparent<PerPixel>` (line 181): Alpha-blends `n` source pixels through a per-pixel lightmap. Reads `src[0..n-1]`, `lightmap`, `n`. Writes `dst[0..n-1]`.
12. `RenderLineTransparent<debug>` (line 187): Debug fallback: blends destination with a debug color from `tbl`. Reads `dst`, `tbl`, `DBGCOLOR`, `n`. Writes `dst[0..n-1]`.
13. `RenderLineTransparentOrOpaque` (line 196): Dispatches to transparent or opaque line renderer at compile time. Reads `dst`, `src`, `width`, `tbl`, `lightmap`. Writes `dst[0..width-1]`.
14. `RenderLineTransparentOrOpaqueN` (line 208): Same as above but with compile-time-constant pixel count `N`; uses direct fill for dark+opaque and direct copy for lit+opaque. Reads `dst`, `src`, `tbl`, `lightmap`. Writes `dst[0..N-1]`.
15. `RenderLineTransparentAndOpaque` (line 220): Renders a single line split into an opaque prefix and a transparent suffix (or vice versa). Reads `dst`, `src`, `prefixWidth`, `width`, `tbl`, `lightmap`. Writes `dst[0..width-1]`.
16. `RenderLine` (line 232): Renders one line, handling solid/transparent masks or computing the opaque/transparent split from `prefix`. Reads `dst`, `src`, `n`, `tbl`, `lightmap`, `prefix`. Writes `dst[0..n-1]`.
17. `CalculateClip` (line 263): Computes how much of a tile at `(x,y)` with size `(w,h)` is visible within `out`. Reads `x`, `y`, `w`, `h`, `out`. Writes return `Clip` struct.
18. `RenderSquareFull` (line 276): Renders a full unclipped square tile (all `Height` lines). Reads `src`, `tbl`, `lightmap`. Writes `dst` over `Height` lines of `Width` pixels each.
19. `RenderSquareClipped` (line 285): Renders a square tile clipped to the visible region. Reads `src`, `tbl`, `lightmap`, `clip`. Writes `dst` over `clip.height` lines of `clip.width` pixels each.
20. `RenderSquare` (line 295): Dispatches to full or clipped square rendering. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
21. `RenderTransparentSquareFull` (line 305): Renders a full transparent square using RLE-encoded source data with a per-line prefix mask. Reads `src` (RLE), `tbl`, `lightmap`, `height`. Writes `dst` over `height` lines.
22. `RenderTransparentSquareClipped` (line 329): Renders a transparent square clipped on all sides, consuming RLE source data and skipping clipped regions. Reads `src` (RLE), `tbl`, `lightmap`, `clip`. Writes `dst`.
23. `RenderTransparentSquare` (line 410): Dispatches to full or clipped transparent square rendering. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
24. `CalculateDiamondClipY` (line 428): Splits vertical clipping into lower-triangle and upper-triangle portions for diamond shapes. Reads `clip`. Writes return `DiamondClipY` struct.
25. `CalculateTriangleSourceSkipLowerBottom` (line 447): Computes the number of source pixels to skip when `numLines` bottom lines are clipped from a triangle. Reads `numLines`. Writes return value only.
26. `CalculateTriangleSourceSkipUpperBottom` (line 452): Computes source pixel offset to skip when `numLines` bottom lines of the upper triangle are clipped. Reads `numLines`. Writes return value only.
27. `RenderTriangleLower` (line 458): Renders the 16-line lower half of a triangle with hardcoded widths (2,4,…,32). Reads `src`, `tbl`, `lightmap`. Writes `dst` over 16 lines, advancing `src` by 272 and `dst` by 16 lines.
28. `RenderTriangleUpper` (line 481): Renders the 15-line upper half of a triangle with hardcoded widths (30,28,…,2). Reads `src`, `tbl`, `lightmap`. Writes `dst` over 15 lines.
29. `RenderLeftTriangleLower` (line 501): Renders the lower half of a left triangle, offsetting dst by `XStep*(LowerHeight-1)` to account for the slanted left edge. Reads `src`, `tbl`, `lightmap`. Writes `dst`.
30. `RenderLeftTriangleLowerClipVertical` (line 508): Renders the lower half of a left triangle with vertical clipping. Reads `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
31. `RenderLeftTriangleLowerClipLeftAndVertical` (line 521): Renders the lower half of a left triangle clipped on the left and vertically. Reads `clipLeft`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
32. `RenderLeftTriangleLowerClipRightAndVertical` (line 537): Renders the lower half of a left triangle clipped on the right and vertically. Reads `clipRight`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
33. `RenderLeftTriangleFull` (line 551): Renders a full left triangle (lower + upper halves). Reads `src`, `tbl`, `lightmap`. Writes `dst`.
34. `RenderLeftTriangleClipVertical` (line 559): Renders a left triangle with only vertical clipping. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
35. `RenderLeftTriangleClipLeftAndVertical` (line 574): Renders a left triangle clipped left and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
36. `RenderLeftTriangleClipRightAndVertical` (line 592): Renders a left triangle clipped right and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
37. `RenderLeftTriangle` (line 610): Top-level dispatch for left triangle: full, vertical-only, left+vertical, or right+vertical. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
38. `RenderRightTriangleLower` (line 626): Renders the lower half of a right triangle (no horizontal offset). Reads `src`, `tbl`, `lightmap`. Writes `dst`.
39. `RenderRightTriangleLowerClipVertical` (line 632): Lower half of right triangle with vertical clipping. Reads `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
40. `RenderRightTriangleLowerClipLeftAndVertical` (line 644): Lower half of right triangle clipped left and vertically. Reads `clipLeft`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
41. `RenderRightTriangleLowerClipRightAndVertical` (line 657): Lower half of right triangle clipped right and vertically. Reads `clipRight`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
42. `RenderRightTriangleFull` (line 671): Renders a full right triangle (lower + upper). Reads `src`, `tbl`, `lightmap`. Writes `dst`.
43. `RenderRightTriangleClipVertical` (line 678): Right triangle with vertical clipping only. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
44. `RenderRightTriangleClipLeftAndVertical` (line 692): Right triangle clipped left and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
45. `RenderRightTriangleClipRightAndVertical` (line 709): Right triangle clipped right and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
46. `RenderRightTriangle` (line 725): Top-level dispatch for right triangle. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
47. `RenderTrapezoidUpperHalf` (line 741): Renders the upper half of a trapezoid (16 lines, full width, with optional mask-based opaque/transparent split). Reads `src`, `tbl`, `lightmap`. Writes `dst`.
48. `RenderTrapezoidUpperHalfClipVertical` (line 768): Upper trapezoid half with vertical clipping. Reads `clip`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
49. `RenderTrapezoidUpperHalfClipLeftAndVertical` (line 780): Upper trapezoid half clipped left and vertically. Reads `clip`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
50. `RenderTrapezoidUpperHalfClipRightAndVertical` (line 792): Upper trapezoid half clipped right and vertically. Reads `clip`, `clipY`, `src`, `tbl`, `lightmap`. Writes `dst`.
51. `RenderLeftTrapezoidFull` (line 804): Renders a full left trapezoid (triangle lower + trapezoid upper). Reads `src`, `tbl`, `lightmap`. Writes `dst`.
52. `RenderLeftTrapezoidClipVertical` (line 812): Left trapezoid with vertical clipping. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
53. `RenderLeftTrapezoidClipLeftAndVertical` (line 822): Left trapezoid clipped left and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
54. `RenderLeftTrapezoidClipRightAndVertical` (line 832): Left trapezoid clipped right and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
55. `RenderLeftTrapezoid` (line 842): Top-level dispatch for left trapezoid. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
56. `RenderRightTrapezoidFull` (line 858): Renders a full right trapezoid. Reads `src`, `tbl`, `lightmap`. Writes `dst`.
57. `RenderRightTrapezoidClipVertical` (line 865): Right trapezoid with vertical clipping. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
58. `RenderRightTrapezoidClipLeftAndVertical` (line 874): Right trapezoid clipped left and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
59. `RenderRightTrapezoidClipRightAndVertical` (line 883): Right trapezoid clipped right and vertically. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
60. `RenderRightTrapezoid` (line 892): Top-level dispatch for right trapezoid. Reads `clip`, `src`, `tbl`, `lightmap`. Writes `dst`.
61. `RenderTileType` (line 908): Dispatches to the correct shape renderer based on `TileType`. Reads `tile`, `dst`, `src`, `tbl`, `lightmap`, `clip`. Writes `dst`.
62. `RenderLeftTrapezoidOrTransparentSquare` (line 933): Dispatches between transparent square and left trapezoid for left-mask rendering. Reads `tile`, `src`, `tbl`, `lightmap`, `clip`. Writes `dst`.
63. `RenderRightTrapezoidOrTransparentSquare` (line 948): Dispatches between transparent square and right trapezoid for right-mask rendering. Reads `tile`, `src`, `tbl`, `lightmap`, `clip`. Writes `dst`.
64. `RenderLeftTrapezoidOrTransparentSquareDispatch` (line 963): Selects lighting mode and dispatches left-trapezoid/transparent-square rendering. Reads `tile`, `lightmap`, `tbl`, options. Writes `dst`.
65. `RenderRightTrapezoidOrTransparentSquareDispatch` (line 977): Selects lighting mode and dispatches right-trapezoid/transparent-square rendering. Reads `tile`, `lightmap`, `tbl`, options. Writes `dst`.
66. `RenderTileDispatch` (line 991): Selects lighting mode and dispatches to `RenderTileType`. Reads `tile`, `lightmap`, `tbl`, options. Writes `dst`.
67. `TileTypeToString` (line 1009): Converts a `TileType` to a human-readable string. Reads `tileType`. Writes return value only.
68. `MaskTypeToString` (line 1024): Converts a `MaskType` to a human-readable string. Reads `maskType`. Writes return value only.
69. `RenderTileFrame` (line 1040): Public entry point: computes clip, selects dispatch path by mask type, and renders one tile frame onto the surface. Reads `out`, `lightmap`, `position`, `tile`, `src`, `height`, `maskType`, `tbl`. Writes `out` (the surface pixels).
70. `world_draw_black_tile` (line 1080): Renders a pair of black left+right triangles to fill a tile footprint (used for unexplored/black areas). Reads `out`, `sx`, `sy`. Writes `out` (the surface pixels).

---

## Constants that fix a size in pixels or tiles

| Constant | Value | Line |
|----------|-------|------|
| `Width` | `DunFrameWidth` (64) | 37 |
| `Height` | `DunFrameHeight` (32) | 40 |
| `LowerHeight` | `DunFrameHeight / 2` (16) | 43 |
| `TriangleUpperHeight` | `(DunFrameHeight / 2) - 1` (15) | 46 |
| `TrapezoidUpperHeight` | `DunFrameHeight / 2` (16) | 49 |
| `TriangleHeight` | `DunFrameTriangleHeight` (31) | 51 |
| `XStep` | `2` | 54 |