# The interface

`game/ui.cpp` draws DevilutionX's panels on 8 bit surfaces (dot 0 transparent, pitch 640): the window (640 x 352, the top of
the original 640 x 480 screen), and this port's own HUD (640 x 56) and sections' line (640 x 24) in place of the original's panel. It reads the game and draws; `game/ui.h` is what it offers.

## What draws what

| What | Code | Redrawn when |
| --- | --- | --- |
| HUD: life and mana, belt, spell, words, buttons' hint | `Bar`, DevilutionX's `DrawInvBelt`, `DrawSpell` and `DrawInfoBox` moved there, `HintNow` | that part's value changes; `ui_hud_box` and `ui_hud_cells` say which cells changed |
| The sections, the open one lit | `ui_tabs_draw` | another one opens, or the language changes |
| Character, quest log (left), inventory, spell book (right) | `DrawChr`, `DrawQuestLog`, `DrawInv`, `DrawSpellBook` over an unpacked background | that half's state changes |
| Shop and townsfolk text, quest text, messages, spell list, unique item's box, level up, durability, death, pause | `DrawSText`, `DrawQText`, `DrawDiabloMsg`, `DrawSpellList`, ... | any of them changes (then the whole window) |
| Quest text scrolling | its eight lines over black | each dot of scroll |
| The pad's cursor or the held item | on top, over what it saved | it moves |

Half transparent backgrounds are solid black (`ui_black`). The two handed weapon's ghost in the other hand is a checkerboard.
The shop's selector stars don't spin. The death's words are ours ("Press START to restart in town.").

## The caller

- `ui_start(UI.BIN)` right after the tables are read and **before the game is made**: the game measures item names with the panel's
  font (`StringInPanel`), so the font has to be there.
- `ui_draw(window, hud)` whenever the screen may have changed. Both buffers keep their dots between calls.
- The quest text no longer closes itself from the drawing: when `ui_qtext_done()`, set `qtextflag = false`.

## Build

    wsl -e sh -c "sh logic/ui-pc.sh"     # from the project's folder; makes ~/diablo-ui/ui_pc
    py tools/make_ui.py                                                         # patched-play/, patches/ui.patch
    py -3.14t tools/packui.py                                                   # data/disc/UI.BIN (needs ui_pc built)

A build with the interface needs `-DDIABLO_UI -Igame`, the sources of `logic/ui-sources.txt`, and `logic/noscreen.cpp` without its
`IsPointWithinClx`, `ClxDraw` and `ClearClxDrawCache` stubs and `logic/base.cpp` without `GetLineWidth`, `GetLineHeight` and
`WordWrapString` (`logic/ui-pc.sh` makes such copies). Every change in the copied files is under `DIABLO_UI`.

Pictures: run `ui_pc` with `UI_BLOCK`, `UI_PAL`, `UI_SHOTS`, `UI_SCRIPT=tests/ui/shots.txt` and a text of `seed 1` and
`pad 0 0000` (which keeps the bot away), then `py -3.14t tests/ui/png.py <folder>`.

The pause and its options: the same with `UI_SCRIPT=tests/ui/options.txt`, `tests/ui/options-pad.txt` and 130 ticks; the language is changed
in it, after the second picture.

The map over the game against the original's: a script of `3 chart 120` and 6 ticks, with `LEVEL=0`, `1` and `2` in `logic/ui-pc.sh`. It says
`CHART WRONG` if a dot differs, and its control must be seen.

In Spanish: the same with `SPANISH=data/disc/SPANISH.BIN`, which is also what the console's setting is then. No word is
painted in the art. The character's words are written over its boxes as the window is drawn.

## Missing

- The gold splitting box (`DrawGoldSplit`).
- The files read in place must never be freed: `FreeGameMem()` and the other `Free*` of the original must not run with the
  interface started.

## Memory (PC build, x86-64, -O1, not the SH-2's)

- UI.BIN: 352,192 bytes in memory for the whole game. `belt` 6,496, items 70,035, the four side
  backgrounds 97,952, icons 49,523, fonts and their colours about 41,000.
- Heap: the sprites are read in place. The draws left at most 128 bytes; a run with drawing and one without ended 176 bytes apart.
- Static: 19.5 KB in `ui.o` (scratch 8,192; cell hashes 5,760; under the cursor 4,988). `clx_render.cpp`'s outline cache is 8,216
  bytes, `text_render.cpp` 4.9 KB.
- Stack: largest frames `Inflate` 1,648, the outline 1,456, `ui_draw` 704.
- Code: `ui.o` 23 KB, `text_render.o` 20 KB, `clx_render.o` 16 KB before the linker drops what nothing calls.
