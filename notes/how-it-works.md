# How it works

The figures are in [measured.md](measured.md), the steps to build it in [building.md](building.md).

## The discs

`CMakeLists.txt` makes several. `play` is the game. The others are measurements: `measure` (the picture alone, `src/main.c`), `logic` (the game's
logic alone, `logic/`), `game` (both) and `title` (the title screen by itself).

## The picture

- **Floor and walls:** NBG0, 8x8 cells of 256 colours, a ring of 704 x 480 dots in VRAM banks A0, A1 and part of B0, for the whole 640 x 448
  screen. Only the 32 x 16 parts that come in at an edge are drawn, before the view reaches them.
- **Light:** a cell's palette, one of 8, is its light level. A change writes names, not dots.
- **Characters:** VDP1 sprites. The CPU takes each frame out of its file through the light's table and cuts it by the walls in front. Both SH-2 share
  them. A picture changes 20 times a second, the game's rate; the scroll goes at 60.
- **Janus's liblayer2d** holds the floor's place in the VDP2 (`page_plane.h`), the VDP1's list with the window and the HUD as runs that stay in its
  memory (`draw_list.h`), the characters' pictures (`texture_cache.h`) and the title's letters (`text.h`). The program writes the dots and the
  names itself.
- **The map over the game** (`game/chart.c`): NBG1, 16 colours, scrolled with the hero by two registers. The original draws its lines, a block of
  32 x 32 dots at a time in the time a frame has to spare, and equal cells are kept once: 192 at the most of the 1,468 there is room for. Its colours
  are where the darkest light's were, which is all black: a cell in the dark is a clear one. With a window open it goes under the sprites.
- **Windows and HUD:** VDP1 sprites over the rest. The original's panel is made for a mouse, so there is none under the game.
- **Life and mana** are the original's orbs, the demon's and the angel's, cut out of its panel (`tools/orbs.py`), at the sides with the spell and
  the belt between them. With a window open there are small ones: the HUD's plane is kept in parts, a sprite each, and only their places change.
  The large ones took 26 KB from the characters' memory (`game/view.c`, `PICTURES_SIZE`).
- **Colour 254** can't be in a sprite: with the VDP2's 8 bit sprites it is the shadow code and shows what is behind (it opened holes in the
  inventory). The packers put the nearest colour in its place.
- **The pause doesn't blink:** the VDP1 shows the window out of the memory it is drawn in, and one cleared and drawn anew at every step lost its
  lines for two fields. A step draws only the lines that change, 32 rows at a time in other memory (`game/ui.cpp`, `BandsDraw`).
  `tests/ui/hud.txt` compares every step with the window drawn whole.

The interface is described in [ui.md](ui.md), the title in [title.md](title.md), the art's files in [art-format.md](art-format.md) and the sound in
[sound.md](sound.md).

## The logic

DevilutionX's own C++ (commit 7215ce7), compiled for the SH-2 with no SDL, Lua, network or `std::format`; `logic/shim/` stands in for what it
includes. `patches/logic-fast.patch` changes no result, only the way to it:

- **The path finder** looked for each tile in a table of lists, asked what stands on it up to 8 times, and went through everything within 25 steps
  when the hero had a crowd around. Now it is a grid, each tile is asked once, and a hero with no free tile beside is seen at once. A monster's
  search also stops at the first tile that can't be on a path of 25 steps or fewer: the slowest tick was four of them, 2,726 tiles gone through
  before and 589 now. `tests/path_same.sh`: 120,000 random paths, all the same step by step.
- **A monster's choice of enemy** went through every other monster looking for a golem. With no golem about it doesn't.
- **The hero's walk tags** were cleaned by asking whose each of the 12,544 tiles is, 17 ms a time. Now it reads four at once.

## The logic on the screen

`game/scene.cpp` draws the monsters' state as DevilutionX's `scrollrt.cpp` does, and `game/view.c` draws the level, its light and its characters.

- **The clock:** 20 ticks a second and a frame every 2 fields; what walks is drawn on its way between two ticks. While the slave SH-2 makes a
  frame's pictures, the master runs the tick the next one needs.
- **The art** is in the cartridge, each frame packed by itself (Huffman, `tools/packart.py`).
- **A picture is made again only when it is another one:** another frame, another light, or it moved with a wall in front. Until then it stays in the
  VDP1's memory, which Janus's `texture_cache.h` gives out.
- **The monsters' sprites** are pointers to nothing in the logic. The disc gives the game stand-ins from whose address come the kind, the animation
  and the direction, so the game's own code chooses each picture, a corpse's too.
- **A door that opens** is another number in `dPiece`: the tiles about the ring are compared with the ones it was drawn with.

## The played game

- **The start** is the ChevimanPorts picture (`game/still.c`), on the screen while the disc is read, and then the title. Without the 4 MB cartridge
  a notice comes up instead, in the game's letters over its town with the menu's logo burning; it is read and unpacked through low work RAM
  alone (`tools/packstill.py`).
- **Saving** keeps the hero, the quests and the levels' seeds in the console's internal memory, on coming into town and on the pause; a level
  begins anew after a load. The file is made empty at the first start, so that a full memory is known before there is a hero to lose. The notices
  for a full, unformatted or failing memory and a save that can't be read come before the title and wait for A.
- **Options** (`logic/choices.cpp`): language, music and effects volume, and what each of the eight buttons does. They work as they are changed
  and are kept in a file of their own when the page is closed. The logic gets the buttons already changed, so a recorded game plays the same
  whatever was chosen.
- **Language** (`logic/language.cpp`): the console's own setting the first time, then the one chosen in the options. The Spanish is DevilutionX's
  and this port's own words, packed by `tools/packlang.py` in a file of 68 KB that stays in low work RAM, the speeches compressed.
- **Whom the pad points at** (`logic/fast/melee_target.inc`): the monsters within 45 degrees of the direction that is pressed, up to six steps
  away, go before a nearer one; with no direction it is the way the hero faces, and then only if nobody is beside him. While the button is held
  the step that the direction asks for isn't taken if the target is that way: sent every tick, it took the place of the blow. In town it is the
  people up to five steps away (`towners_near.inc`), the cows last.
- **What asked for a mouse** goes by the pad: in the spell book the cross moves a frame from spell to spell and A makes that one ready; telekinesis
  goes to the nearest lit item or object within 8 steps that the hero sees, or to the monster in front; a scroll with a target becomes the ready
  spell. Gold is picked up and the belt filled by themselves, and the options turn both off. A Saturn mouse isn't read
  (https://github.com/cheviman/diablo-saturn/issues/5).
- **Memory:** the tiles, objects and monster animations a level can't use are cut out as they load, so that every level fits in the 4 MB cartridge.
  The town's maps (133 KB) are read from the disc again for the town, and a level whose monsters might not fit sends more of its tiles to low work
  RAM. Before that some 4 % of the new games had a level that didn't fit and stopped at its loading. The doors are closed in the map while the tiles
  are chosen: one found open on coming back had no closed picture.
- **Loading** shows the original's pictures and bar (`tools/packcut.py`), in the VDP1's memory, with none of the work RAM.
- **The music** goes on after a read of the disc: the hero's other weapon is another file, and the track plays again from where the read cut it.
- **The seed** and a saved game's date are the console's clock, which Janus reads once `smpc_peripheral_init()` has run.
- **The control:** a disc made with `-DPLAY_SAY=ON` says each change of the pad with its tick, and a sum of the game's state every 100 ticks, into
  its own memory (`logic/said.h`; the serial port hung it in Mednafen,
  https://github.com/cheviman/saturn-fullset/issues/1117). The PC plays that same text (`tests/play/replay.sh`) and has to give the same sums:
  the picture, the HUD and the sound may change nothing.

## Ideas not done

- The light's change cheaper: only the names whose level changes, on the slave, away from the strips.
- The hero's other weapon without stopping the game.
- The hero through a wall in front isn't drawn.
- Splitting gold; items over monster level 16 have no picture of their own; one hero, no choice of class or name.
