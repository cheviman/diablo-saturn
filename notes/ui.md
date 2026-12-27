# The interface

`game/ui.cpp` draws DevilutionX's panels on two 8 bit surfaces (dot 0 transparent, pitch 640): the window (640 x 352, the top of
the original 640 x 480 screen) and the bottom (640 x 144, its last rows). It reads the game and draws; `game/ui.h` is what it offers.

## What draws what

| What | Code | Redrawn when |
| --- | --- | --- |
| Panel, globes, belt, spell icon, info box | DevilutionX's `DrawFlask*`, `DrawInvBelt`, `DrawSpell`, `DrawInfoBox` over `panel` | that part's value changes; `ui_bottom_box` and `ui_bottom_cells` say which cells changed |
| Character, quest log (left), inventory, spell book (right) | `DrawChr`, `DrawQuestLog`, `DrawInv`, `DrawSpellBook` over an unpacked background | that half's state changes |
| Shop and townsfolk text, quest text, messages, spell list, unique item's box, level up, durability, death, pause | `DrawSText`, `DrawQText`, `DrawDiabloMsg`, `DrawSpellList`, ... | any of them changes (then the whole window) |
| Quest text scrolling | its eight lines over black | each dot of scroll |
| The pad's cursor or the held item | on top, over what it saved | it moves |

Half transparent backgrounds are solid black (`ui_black`). The two handed weapon's ghost in the other hand is a checkerboard.
The shop's selector stars don't spin. The death's words are ours ("Press START to restart in town.").

## The caller

- `ui_start(UI.BIN)` right after the tables are read and **before the game is made**: the game measures item names with the panel's
  font (`StringInPanel`), so the font has to be there.
- `ui_draw(window, bottom, ui_panel())` whenever the screen may have changed. Both buffers keep their dots between calls.
- The quest text no longer closes itself from the drawing: when `ui_qtext_done()`, set `qtextflag = false`.

## Build

    wsl -e sh -c "cd /mnt/d/vs-cheviman/diablo-saturn && sh logic/ui-pc.sh"     # ~/diablo-ui/ui_pc
    py tools/make_ui.py                                                         # patched-play/, patches/ui.patch
    py -3.14t tools/packui.py                                                   # data/disc/UI.BIN (needs ui_pc built)

A build with the interface needs `-DDIABLO_UI -Igame`, the sources of `logic/ui-sources.txt`, and `logic/noscreen.cpp` without its
`IsPointWithinClx`, `ClxDraw` and `ClearClxDrawCache` stubs and `logic/base.cpp` without `GetLineWidth`, `GetLineHeight` and
`WordWrapString` (`logic/ui-pc.sh` makes such copies). Every change in the copied files is under `DIABLO_UI`.

Pictures: run `ui_pc` with `UI_BLOCK`, `UI_PAL`, `UI_SHOTS`, `UI_SCRIPT=tests/ui/shots.txt` and a text of `seed 1` and
`pad 0 0000` (which keeps the bot away), then `py -3.14t tests/ui/png.py <folder>`.

The pause and its options: the same with `UI_SCRIPT=tests/ui/options.txt`, `tests/ui/options-pad.txt` and 130 ticks; the language is changed
in it, after the second picture.

In Spanish: the same with `SPANISH=data/disc/SPANISH.BIN`, which is also what the console's setting is then. What is painted in the original's
art is only the words of the panel's six buttons: UI.BIN has them twice, the Spanish ones made as DevilutionX makes its own, and `game/ui.cpp`
copies the language's into the panel. The character's words are written over its boxes as the window is drawn.

## Missing

- The gold splitting box (`DrawGoldSplit`).
- Nothing was built or run for the Saturn; no time there is measured.
- The files read in place must never be freed: `FreeGameMem()` and the other `Free*` of the original must not run with the
  interface started.

## Memory (PC build, x86-64, -O1; the SH-2's numbers are not measured)

- UI.BIN: 393,648 bytes in memory for the whole game, over the 350 KB aimed at. `panel` 92,160, items 70,035, the four side
  backgrounds 97,952, icons 49,523, fonts and their colours about 41,000.
- Heap: the sprites are read in place. The draws left at most 128 bytes; a run with drawing and one without ended 176 bytes apart.
- Static: 19.5 KB in `ui.o` (scratch 8,192; cell hashes 5,760; under the cursor 4,988). `clx_render.cpp`'s outline cache is 8,216
  bytes, `text_render.cpp` 4.9 KB.
- Stack: largest frames `Inflate` 1,648, the outline 1,456, `ui_draw` 704.
- Code: `ui.o` 23 KB, `text_render.o` 20 KB, `clx_render.o` 16 KB before the linker drops what nothing calls.
