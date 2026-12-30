# diablo-saturn

[![Made with Janus](https://img.shields.io/badge/Sega_Saturn-made_with_Janus-2b4c9b)](https://github.com/cheviman/saturn-fullset)
[![Tested on chevoz](https://img.shields.io/badge/tested_on-chevoz-e07a1f)](https://github.com/cheviman/saturn-chevoz)

Diablo on the Sega Saturn, from DevilutionX's game logic, with Janus for the picture, the loading and the sound. Started on
26-12-2026. The shareware's part (the town, levels 1 and 2, the warrior) can be played with the pad on the `play` disc; what of it has
been seen running, and where, is in "The played game". The discs before it are measurements: `measure` (the picture alone, `src/main.c`),
`logic` (the game's logic alone, `logic/`) and `game` (both), and `title` is the title screen by itself.

DevilutionX's licence (Sustainable Use License 1.0) allows only free, non-commercial distribution. The game's data is never in
the repository: each player brings their own `DIABDAT.MPQ` (here, the shareware's `spawn.mpq`). `LICENSE.md` is DevilutionX's, whose
terms go with every copy; `patches/` is what is changed of its files.

## How the picture is made

- **Floor and walls:** NBG0, 8x8 cells of 256 colours, a ring of 704x480 dots in A0, A1 and part of B0, for
  the whole 640x448 screen. Only the 32x16 parts that come in at an
  edge are drawn, before the view reaches them.
- **Light:** a cell's palette, one of 8, is its light level. A change writes names, not dots.
- **Characters:** VDP1 sprites. The CPU takes each frame out of its CL2 through the light's table and cuts it by the walls in
  front. Both SH-2 share them. A picture changes 20 times a second, the game's rate; the scroll goes at 60.
- **By Janus's liblayer2d:** the floor's place in the VDP2 (`page_plane.h`), the VDP1's list with the window and the HUD as runs that stay in
  its memory (`draw_list.h`), the characters' pictures (`texture_cache.h`), and the title's letters (`text.h`). The program writes the dots and
  the names itself.
- **Windows and HUD:** VDP1 sprites over the rest. There is no panel under the game: it is made for a mouse.
- **The life and the mana** are the original's orbs, the demon's and the angel's, cut out of its panel (`tools/orbs.py`). They stand at the
  sides with the spell and the belt between them. With a window open there are small ones, for the large ones would cover it: the HUD's
  plane is kept in parts, a sprite each, and only their places change. The large ones took 26 KB from the
  characters' memory (`game/view.c`, `PICTURES_SIZE`: 186 KB, and 76 the most that a fight has had on the screen).

## Measured

In the emulator, 480 fields a phase, `spawn.mpq`'s Skeleton King map (`sklkng1.dun`). `notes/*.sci` has each run.

| | 9 characters | 14 characters (19 at most) |
|---|---|---|
| Master CPU, mean of a 16.7 ms field, second run | 6.8 ms | 9.0 ms |
| VDP1 drawing, worst | 1.5 ms | 2.5 ms |

**60 fps is not reached yet.** The mean fits, the peaks don't: 480 pictures took 508 and 509 fields in the second run, some 8 of the
extra ones the timing's own, the other 20 the light's changes, 12.3 ms each. Spreading the change over 4 fields was worse
(`notes/third-run.sci`: 534 and 553 fields, and the change 21.6 ms in all), so it is back in one field.
//? Why each quarter took 5.4 ms and not 3: maybe the writes to VRAM wait more during the display. Those fields are also the ones
where a strip starts. To try: only the names whose level changes, on the slave, away from the strips.

Memory of a full level (`tools/memory.py`): monsters 3.0 to 4.3 MB as they are, 1.5 to 2.5 MB packed by direction; the hero with
one weapon 1.6 MB, packed 1.0; the objects 0.2 and the spells found 0.65, packed. The level's blocks: 0.74 MB (cathedral).

## The game's logic

DevilutionX's own C++ (commit 7215ce7), compiled for the SH-2 with no SDL, Lua, network or `std::format`: `logic/`, the `logic` disc.
Level 4 of the cathedral, seed 0x1234567, and the game's own ticks, 20 a second: there are 50 ms for each. `logic/main.cpp` sums the
monsters', the hero's and the random numbers' state every 40 ticks, and the 12 sums are the same as the same code's on a PC
(`logic/pc.sh`).

| A tick, in the emulator | Original, -Os: mean / worst | `patches/logic-fast.patch`, -O2 where it counts: mean / worst |
|---|---|---|
| The level as made, 150 monsters | 22.5 / 57.7 ms | 8.1 / 16.2 ms |
| 200 monsters, 40 around the hero | 62.6 / 647 ms | 9.0 / 48.1 ms, one tick of 200 over 25 ms |
| 200 monsters, all awake (it doesn't happen) | 108.6 / 631 ms | 13.0 / 29.3 ms |

The patch changes no result, only the way to it:

- **The path finder** looked for each tile in a table of lists, asked what stands on it up to 8 times, and went through everything within
  25 steps when the hero had a crowd around. Now it is a grid, each tile is asked once, and a hero with no free tile beside is seen at
  once. A monster's search also stops at the first tile that can't be on a path of 25 steps or fewer: the slowest tick was four of them,
  2,726 tiles gone through before and 589 now. `tests/path_same.sh`: 120,000 random paths, all the same step by step.
- **A monster's choice of enemy** went through every other monster looking for a golem. With no golem about it doesn't.
- **The hero's walk tags** were cleaned by asking whose each of the 12,544 tiles is, 17 ms a time. Now it reads four at once.

Memory (Janus and the libraries included): in high work RAM 535 KB of code, 24 KB of constants, 398 KB of state and 64 KB of stack; in low,
91 KB of constants and 210 KB of heap. High work RAM ends with some 8 KB free. A monster is 96 bytes, 200 are 19 KB.

## The two together

The `game` disc: level 4 made by the game's generator, its monsters' state drawn as `scrollrt.cpp` does (`game/scene.cpp`), the level, its
light and its characters by `game/view.c`. At most 100 monsters, 80 of the level's own and 20 put around the hero.

- **The clock:** 20 ticks a second and a frame every 2 fields; what walks is drawn on its way between two ticks. While the slave SH-2 makes
  a frame's pictures, the master runs the tick the next one needs.
- **The art** is in the cartridge, each frame packed by itself (Huffman, `tools/packart.py`, `notes/art-format.md`): the
  shareware's come to 3.9 MB, 60 % of their size. Level 4 takes 3.85 of the 4 MB, the logic's files and the tiles' included.
- **A picture is made again only when it is another one**: another frame, another light, or it moved with a wall in front. Until then
  it stays in the VDP1's memory, which is given out by Janus's `texture_cache.h`: it stays while there is room, and
  another one with the same frame, colours and walls has the same picture.
- **The monsters' sprites** are pointers to nothing in the logic. The disc gives the game stand-ins from whose address come the kind, the
  animation and the direction, so the game's own code chooses each picture, a corpse's too.
- **A door that opens** is another number in `dPiece`: the tiles about the ring are compared with the ones it was drawn with.

Measured in the emulator (`notes/game3.txt`, 26-12-2026; `game/view.c` and `game/scene.cpp` have changed since, and this disc has only been built again); the 12 sums are the PC's (`notes/s-pc100.txt`), so the picture changes nothing:

| Scene, 10 s each but the last, 2 s | Frames a second | A tick: mean / worst | Frames in 2 fields | Things shown: mean / most |
|---|---|---|---|---|
| The level, 80 monsters, the hero walking | 29.7 | 6.5 / 15.0 ms | 293 of 297 | 5 / 6 |
| 100 monsters, 20 around the hero | 29.3 | 9.2 / 22.3 ms | 281 of 293 | 17 / 18 |
| The same, all awake | 29.4 | 9.3 / 21.8 ms | 56 of 58 | 17 / 17 |

The master waits some 14 to 20 ms of each 33. Before the tick and the pictures went at once it was 26.3 in the second scene
(`notes/game1.txt`). //? Which frames take a third field wasn't traced: the likely ones are where the hero turns back, and a column and a
row of the ring come at once (23 ms at most), and the ones with the path finder's slowest ticks (22 ms).

Memory left: 33 KB of high work RAM with a stack of 40 KB (the hero's setup needs 16 KB of it at once), some 220 KB of low.


## The played game

The `play` disc (`logic/play.cpp`): title, town with its people and shops, levels 1 and 2, the HUD and the windows, sound, music from CD
tracks, and the hero kept in the console's internal memory (1,568 bytes: the hero, the quests and the levels' seeds, on coming into the
town and on the pause; a level begins anew after a load).

- **The start** is the ChevimanPorts splash (`game/still.c`), on the screen while the disc is read, and then the title. Without the 4 MB
  cartridge, with none or with the 1 MB one, the notice comes up instead, in the game's letters over its town, with the menus'
  logo burning: it is read and unpacked through low work RAM alone. All of them are `tools/packstill.py`'s.
- **The saved game's notices** are the same kind of screen, before the title and until A is pressed: no room in the backup memory, not
  formatted, an error of its, or a saved game that can't be read (until then the game said nothing and began a new one). The file is made
  at the first start, empty, so that a full memory is known before there is a hero to lose. The pause says whether the game was saved.
- **The options** (`logic/choices.cpp`) are in the title's menu and in the pause: the language, the music's volume, the effects', and what each of the
  eight buttons does, the pad's directions and START apart. They work as they are changed and are kept in a file of their own, one block,
  when the page is closed. The logic gets the buttons already changed, so a recorded game plays the same whatever was chosen.
- **English and Spanish** (`logic/language.cpp`): the console's own setting the first time, and then the one chosen in the options, which
  changes everything at once. The Spanish is DevilutionX's (`Translations/es.po`) and this port's own words, put by `tools/packlang.py`
  in a file of 68 KB that stays in low work RAM, the speeches packed. The voices are in English. A recorded game gives the same sums in
  both: `tests/play/replay.sh` plays each one twice.

The buttons as they are at first; the options change them:

| Pad | |
|---|---|
| Cross | walks, moves in the windows |
| A | hits, talks, uses what is in front; in a shop, takes the line |
| B | opens doors and chests, picks up; in a shop, goes back |
| C | casts the spell that is chosen |
| X / Y | drinks a life / mana potion of the belt |
| Z | inventory |
| R | the ready spell and the one of before, one for the other |
| L | hits without a step while it is held |
| L + R, L + Z, L + C | spell book, quests, spell to use |
| With a window open: L / R | the section before / after: inventory, character, spells, quests, map |
| B, and Z in the inventory | closes it |
| START | pause; after dying, back to the town |

The game takes the whole screen. Over it, at the bottom: the ready spell, life and mana, the belt, and what the hero has in front. One window is
open at a time, under a line with the five sections where the open one is lit; what its buttons do is said over the belt, which is seen
with the inventory too, by the letters that the player has given them. The pause is one list: the game, the five sections and the options.
The map is a page of the pause: the original's automap, moved with the cross and closed with B.
Drawing the map takes 0.27 s in level 1, so it moves in steps, and a sound effect can be cut by it.

- **What asked for a mouse** goes by the pad: in the spell book the cross moves a frame from spell to spell and A makes that one the ready
  spell; telekinesis goes to the nearest lit item or object within 8 steps that the hero sees, or to the monster in front; a scroll with a
  target becomes the ready spell. Gold is picked up and the belt filled again by themselves, and the options turn both off.
  `tests/play/actions.sh` plays each of these on the PC. A Saturn mouse isn't read (https://github.com/cheviman/diablo-saturn/issues/5).

- **The pause doesn't blink:** the VDP1 shows the window out of the memory it is drawn in, and one that was cleared and drawn anew at
  every step lost its lines for two fields. A step draws only the lines that change, 32 rows at a time in other memory
  (`game/ui.cpp`, `BandsDraw`). `tests/ui/hud.txt` compares every step with the window drawn whole.

- **The control:** a disc made with `-DPLAY_SAY=ON` says each change of the pad with its tick and a sum of the game's state every 100 ticks, into its own memory (`logic/said.h`:
  the serial port hung it in Mednafen, https://github.com/cheviman/saturn-fullset/issues/1117). The PC plays that same
  text (`tests/play/replay.sh`) and has to give the same sums: the picture, the HUD and the sound may change nothing.
- **Memory:** level 1 with all of the shareware's kinds is 4.7 MB as packed, and the cartridge has 4. The tiles, the objects and the
  monsters' animations that a level can't use are cut out as they are loaded: 3,969,024 bytes in the first run.
- **Loading** shows the original's pictures and bar (`tools/packcut.py`), in the VDP1's memory, with none of the work RAM.

- **Colour 254** can't be in a sprite: with the VDP2's 8 bit sprites it is the shadow code, and shows what is behind (it opened holes in
  the inventory). The packers put the nearest colour in its place, in the lights' tables, the windows and the loading pictures.
- **The seed** and a saved game's date are the console's clock, which Janus reads once `smpc_peripheral_init()` has run.

| Checked | On the PC | In the emulator |
|---|---|---|
| The logic over 6,000 ticks of a recorded game | the 60 sums the same after each change | level 1 as made gives the PC's sum |
| Level 1 in the 4 MB cartridge | by arithmetic (`tools/room.py`) | loads, 88 KB of heap left with the Spanish texts in it |
| HUD, inventory, character, spell book, shop, pause | looked at, 15 screens | by pad, looked at |
| Wearing an item | by pad, looked at | by pad, looked at; the game stops 0.9 s for the hero's other pictures |
| From the town by the cathedral to levels 1 and 2 and back, 1,500 ticks | 15 sums | the same 15; 134 to 150 frames in 5 s (146 to 150 with the old panel) |
| A fight on level 2 with some 10 monsters around, death, back to the town, 1,500 ticks | 15 sums | the same 15; 138 to 150 frames in 5 s (141 to 150 with the old panel) |
| Stairs, items on the floor, arrows, potions, "You have died" | - | looked at |
| Title, saving, the console off and on, CONTINUE | the save loads back the same | the hero of before, in the town |
| The start's notices: no cartridge, the memory full, not formatted, a damaged saved game | - | looked at; A goes on to the title |
| The options: language, volumes and buttons, in the title and in the pause | by pad, looked at | the same after the console off and on; on level 1 C drinks the potion it was given |
| The spell book, telekinesis, gold, scrolls, the sections and the pause by the pad (`tests/play/actions.sh`, `tests/play/drive-actions.sh`) | 33 checks | the same 33, played by the disc, and looked at |
| In Spanish | the five recorded games, the same sums; every window and shop, a speech | title, notices, shop, windows and pause looked at. The shareware has no quests and nobody talks in it, so its speeches are seen on the PC alone |
| Sound by itself (`tests/sound`, `notes/sound.md`) | - | 28 sounds, music, volume and sides against the originals |
| Sound in that fight (`tests/sound/game.py`): 347 sounds asked for, of 25 kinds | - | 333 at the moment they were asked for (the control: 111); the other 14 each have another sound on top |

- **The windows** are drawn into the VDP1's memory in one go, and the one there was is cleared: the inventory takes 277 ms, the character 236,
  the spell book 132, the quests 113 to 142, the map 330, a shop 34 to 80, and closing one some 17. The game waits meanwhile: the
  inventory costs it some 14 fields.
- **A level loads** in 21 s (the town, from START) to 30 s (level 1), most of it the CD's: 2.6 to 4.1 MB are read. It is on chevoz f3ef7547, 30-12-2026,
  which charges the drive's commands; the 15 s said before, and the table's frames above, are an older emulator's.
- **Frames a second on that emulator**, by 5 seconds, 30-12-2026: 29.6 to 30 in the town, 29 to 30 in a fight on level 1 and in one on level 2, and 27.6
  in the most crowded 5 seconds of it. Before the three changes below they were 25 to 29.6, 25.6 to 29.8 and 21 to 21.6.
  - The walk jerked: how far the hero is between two ticks was counted from the field of now and the ticks from the last frame's, so a
    frame that took a field to get ready was a tick ahead and the next one went back. To the side the view went 14, -5 and 6 dots where it
    is 5, 5 and 6 now (measured on the film, field by field). It was the scroll, not the light, which goes by eighths of a tile.
  - A frame begins as soon as the last one's list is sent, and the V blank's interrupts put its scroll: one that takes more than its two fields
    has what the last one had to spare. In the 5 seconds with the most late frames of the walk on level 1 there were 41, and there are 2.
  - The light and the parts of the ring that nobody sees yet are drawn in the time to spare. The monster's name over the belt, 20 ms, goes
    in four frames; drawing its letters is still 16.
- **The music goes on after a read of the disc**: the hero's other weapon is another file, and the track plays again from where the read cut
  it, after 0.6 s without music (`tests/sound/goes_on.py`, `notes/sound.md`). Dying no longer reads.

Not done: splitting gold; items over monster level 16 have no picture of their own; one hero, no choice of class or name.

## Not measured //?

- **The console's memory times.** The disc reads 32 KB of low work RAM and of the cartridge faster than of high work RAM (767 us
  against 1,325), which can't be: the emulator doesn't charge those reads. The real figures are higher.
- **The logic with more than one level and hero:** one cathedral level, a warrior, no spells cast and no golem.
- The art of the levels and classes the shareware doesn't have.
- The light through the walls. In the `measure` disc it is the distance to the hero; `game` has the game's own. In both a wall takes the light of the cell it is drawn on; in the
  game it takes its tile's.
- One run of the first disc ended in an emulator error between frames 1300 and 1500, and one of the `game` disc with code 8F as it began to
  load the art. The same discs ran to the end when run again.
- The picture against the original's, dot by dot: it has been looked at, not compared.

## Next

0. The light's change cheaper (above), for the 60.
1. The hero's pictures with another weapon without stopping the game (0.9 s).
2. The hero through a wall in front isn't drawn.
3. The `play` disc on the console, for the cartridge's and low work RAM's real cost.

## Steps

Before all: `upstream/`, `data/`, `out/` and the discs aren't in the repository. The tools expect the emulator's checks of the
other projects beside this folder (`D:/vs-cheviman`), whose paths are written in them. Janus goes in `janus/`, which isn't in the
repository either, installed there with a copy of its toolchain (`cmake --install <build> --prefix janus`); `JANUS=<folder>` takes another one.
It has to have `page_plane.h`, the list's own memory and its kept runs, `text_width` and the discs' `ASSERTS` (saturn-fullset's aa95b78ca, of 29-12-2026,
in its main since 88c984285): the discs from then on are made with that one. `JOBS=<n>` makes fewer things at once than 14. After changing Janus the build's folder is
cleaned first: ninja doesn't see that its libraries are others.

	git clone https://github.com/diasurgical/devilutionx upstream/devilutionx
	git -C upstream/devilutionx checkout 7215ce74272650e14a5250b7ab42360d8629c010
	(the shareware's spawn.mpq goes in data/)
	py -3.14t -I tools/mpq.py data/spawn.mpq upstream/devilutionx data/spawn

The logic:

	py -3.14t tools/packlogic.py upstream/devilutionx data/spawn data/disc/LOGIC.BIN
	py -3.14t tools/make_fast.py
	B=build-hot sh tools/disc.sh logic_disc -DLOGIC_FAST=ON -DLOGIC_HOT=-O2
	B=build-hot DISC=logic py -3.14t -u tools/crash.py 9000 <name> --sci-until END
	wsl -e sh -c "FAST=1 sh logic/pc.sh; ~/diablo-logic-fast/logic_pc data/disc/LOGIC.BIN"

Both, after the logic's first two and the picture's first:

	py -3.14t -I tools/packart.py data/spawn upstream/devilutionx data/disc/art
	B=build-game sh tools/disc.sh game_disc -DLOGIC_FAST=ON -DLOGIC_HOT=-O2
	B=build-game DISC=game py -3.14t -u tools/crash.py 3700 <name> --sci-until END

The played game, after the above:

	py -3.14t tools/packlogic.py upstream/devilutionx data/spawn data/disc/LOGIC2.BIN data/disc/TABLES.BIN
	py -3.14t tools/make_play.py && py -3.14t tools/make_ui.py
	LEVEL=0 sh logic/ui-pc.sh	(in WSL: packui.py takes a picture that it makes)
	py -3.14t tools/packlang.py	(says which texts have no Spanish)
	py -3.14t tools/padart.py	(only when the CONTROLS page's pad changes: it draws it, and writes game/padart.h)
	py -3.14t -I tools/packtitle.py
	py -3.14t -I tools/packstill.py
	py -3.14t tools/packui.py
	py -3.14t -I tools/packsound.py data/spawn.mpq upstream/devilutionx data/disc/sound
	py -3.14t -I tools/packcut.py data/spawn data/disc
	B=build-next sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2	(the disc to play: it says nothing)
	B=build-pad sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2 -DPLAY_SAY=ON	(for the checks: the drive-*.sh read what it says)
	mkdir -p out/pads && py -3.14t -I tools/pads.py tests/play/hunt.txt 1500 out/pads/PADS.BIN
	B=build-play sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2 -DPLAY_SAY=ON -DPLAY_LEVEL=2 -DPLAY_PADS=out/pads/PADS.BIN	(plays the fight by itself)
	py -3.14t -I tools/pads.py tests/play/wear2.txt 6000 out/pads/wear/PADS.BIN
	B=build-music sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_FAST=ON -DLOGIC_HOT=-O2 -DPLAY_SOUND_SAY=ON -DPLAY_PADS=out/pads/wear/PADS.BIN
	B=build-music py -3.14 -u -I tests/sound/goes_on.py 7300	(the music across two changes of weapon; with numpy, which the 3.14t lacks)

Its control, in WSL, and its runs in the emulator, whose text goes to the first:

	wsl -e sh tests/play/replay.sh
	sh tests/play/drive-pad.sh	(also drive-actions.sh, drive-save.sh, drive-walk.sh, drive-hunt.sh, drive-start.sh, drive-options.sh, drive-changed.sh, drive-spanish.sh)
	wsl -e sh tools/mednafen.sh <name> <the disc's folder> <its .cue> 60	(it boots in Mednafen too: a sheet of pictures)
	py -3.14t -u tools/cost.py 6 old=<disc.cue> new=<disc.cue>	(which of two discs costs the emulator less, in the town)

The picture:

	py -3.14t tools/pack.py data/spawn data/disc
	cmake -S . -B build -G Ninja --toolchain <Janus>/share/janus/cmake/sh2eb-elf.cmake -DJanus_DIR=<Janus>/share/janus/cmake
	cmake --build build
	py -3.14t tools/crash.py 2700 <name> --sci-until END
