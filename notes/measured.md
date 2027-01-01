# Measured

Every figure here comes from an emulator (chevoz), from the PC or from arithmetic. **Nothing has been measured on a console**, though 1.0-shareware
runs on one (RetroNimrods, a Saturn with a SAROO, 01-01-2027). The `.sci` and
`.txt` files of this folder are the runs' own text.

## The played game

On chevoz f3ef7547 (30-12-2026), which charges the drive's commands.

| What | Figure |
|---|---|
| A level loads, from START | 21 s (town) to 30 s (level 1), most of it the CD: 2.6 to 4.1 MB are read |
| Frames a second, by 5 s windows: town | 29.6 to 30 |
| Frames a second: a fight on level 1 and one on level 2 | 29 to 30 |
| Frames a second: the most crowded 5 s of the level 2 fight | 27.6 |

Before the three changes below they were 25 to 29.6, 25.6 to 29.8 and 21 to 21.6.

- The walk jerked: how far the hero was between two ticks was counted from the field of now and the ticks from the last frame's, so a frame that took
  a field to get ready was a tick ahead and the next one went back. Sideways the view went 14, -5 and 6 dots where it is 5, 5 and 6 now (measured
  on the film, field by field).
- A frame begins as soon as the last one's list is sent, and the V blank's interrupts put its scroll: one that takes more than its two fields uses
  what the last one had to spare. In the 5 seconds with the most late frames of the walk on level 1 there were 41, and there are 2.
- The light and the parts of the ring that nobody sees yet are drawn in the time to spare. The monster's name over the belt, 20 ms, goes in four
  frames; drawing its letters is still 16 ms.

Limits of the game (`logic/play.cpp`): 100 monsters a level (`MonstersMost`), against DevilutionX's 200 (`monster.h`, `MaxMonsters`).

| Other | Figure |
|---|---|
| A change of the hero's weapon stops the game | 0.9 s, for the hero's other pictures (on the emulator, by the pad) |
| The music across that read | cut 0.64 s, then goes on from where it was ([sound.md](sound.md)) |
| Saved game | 1,568 bytes in the console's internal memory |
| Level 1 in the 4 MB cartridge | 4.7 MB as packed; what a level can't use is cut as it loads: 3,969,024 bytes in the first run; 88 KB of heap left with the Spanish texts |
| Windows, drawn into the VDP1's memory | inventory 277 ms, character 236, spell book 132, quests 113 to 142, map 330, a shop 34 to 80, closing one about 17 |
| The map over the game, in the fight on level 2 | of some 2,090 frames, 12 took three fields with it and 4 without it; the rest took two, which is 30 a second |
| The map's page, level 1 | 0.27 s to draw, so it moves in steps, and a sound effect can be cut by it |

**A newer Janus (round n39, 01-01-2027) against the one in use (round n33)**, the fight on level 2 with the map on, some 2,090 frames, in chevoz:

| | Round n33 | Round n39 |
|---|---|---|
| Frames of three fields | 12, and 16 with the start's code moved to low work RAM | 10 and 12 |
| Level 2 loaded and made | 4.261 s | 4.261 s |
| The logic's sums | the same | the same |
| High work RAM | | 3.6 to 6 KB more |

It isn't taken for its speed: where the code lies in memory changes the late frames as much as the version does. With it the game links only if the VDP2's start, the
fades and the asserts' words go to low work RAM. Its two lists in the VDP1's memory (`draw_list_frames_set`) were tried too: the wait they
save is 0.1 to 0.95 ms a frame, 10 frames were late against 12, and they take 6 KB from the characters' pictures. Left out.

## The checks of the played game

| Checked | On the PC | In the emulator |
|---|---|---|
| The logic over 6,000 ticks of a recorded game | the 60 sums the same after each change | level 1 as made gives the PC's sum |
| Level 1 in the 4 MB cartridge | by arithmetic (`tools/room.py`) | loads |
| Every dungeon in the 4 MB cartridge (`tests/sweep/sweep.sh fit`) | 100,000 seeds, none out; the fullest level 2 has 2,048 bytes free | seed a964d9b1, one that takes low work RAM: the same bytes and sums |
| Games that play themselves with the sanitizers (`tests/sweep/sweep.sh play`) | 300 of 8,000 ticks, saved and taken up again, with no error (three were too slow for the 600 s limit and were played again to 6,000) | the one that found the door below, before and after |
| HUD, inventory, character, spell book, shop, pause | looked at, 15 screens | by pad, looked at |
| Wearing an item | by pad, looked at | by pad, looked at |
| Town, cathedral, levels 1 and 2 and back, 1,500 ticks | 15 sums | the same 15 |
| A fight on level 2 with some 10 monsters, death, back to town, 1,500 ticks | 15 sums | the same 15 |
| Stairs, items on the floor, arrows, potions, death | - | looked at |
| Title, saving, console off and on, CONTINUE | the save loads back the same | the hero of before, in town |
| The start's notices: no cartridge, memory full, not formatted, damaged save | - | looked at; A goes on to the title, but without the cartridge it stays on the notice |
| Options, in the title and in the pause | by pad, looked at | the same after the console off and on |
| Spell book, telekinesis, gold, scrolls, sections, whom the pad points at, the blow that looks for nobody and pause by the pad (`tests/play/actions.sh`, `drive-actions.sh`) | 61 checks | the same, and the three books' pictures |
| The map over the game (`tests/ui/chart_check.h`, `ui_pc`'s command `chart 120`) | town and both levels, a screen that goes round while the level is seen: dot by dot the original's, at its place | looked at: town, level 2, a walk, the inventory, the pause |
| Talking to everybody in town, from every tile up to four steps away, with A and B, as the game begins and after the dungeon (`tests/play/talk.sh`) | 1,560 talks, and 152 from behind a wall or a fence | from five steps with B, and with A after the console was turned off and on (`drive-talk.sh`) |
| The title with the cartridge's copies at a console's pace, 16 cycles a long word (a copy of chevoz with that figure; its own charges 2): 710 fields from the title to OPTIONS and out | - | 1.0.1: the logo missing one field in six, 149 fields that differ from both beside them. In parts: 4, flames and the fade; the same at 22 cycles. The logo moves every 4 fields in both emulators |
| Going into OPTIONS and back, field by field, in both emulators | - | 1.0.1: 3 or 4 fields with the picture alone, bright on the way in and dark on the way out, and the lines or the logo over the wrong one for 1 or 2. Now to black and from it, with nothing of one screen over the other |
| A fight on level 2 with those slow copies, 1,300 fields | - | no blink: one field that differs from both beside it, in one place of 120 |
| Spanish | five recorded games, the same sums; every window and shop, a speech | title, notices, shop, windows and pause looked at |

The shareware has no quests and nobody talks in it, so the speeches are seen on the PC alone. The disc also boots to the title in Mednafen
(`tools/mednafen.sh`, which has no pad). The sound's figures are in [sound.md](sound.md).

## The game's logic alone

Level 4 of the cathedral, seed 0x1234567, at the game's 20 ticks a second (50 ms for each). `logic/main.cpp` sums the monsters', the hero's and the
random numbers' state every 40 ticks; the 12 sums are the same as the same code's on a PC (`logic/pc.sh`).

| A tick, in the emulator | Original, -Os: mean / worst | `patches/logic-fast.patch`, -O2 where it counts: mean / worst |
|---|---|---|
| The level as made, 150 monsters | 22.5 / 57.7 ms | 8.1 / 16.2 ms |
| 200 monsters, 40 around the hero | 62.6 / 647 ms | 9.0 / 48.1 ms, one tick of 200 over 25 ms |
| 200 monsters, all awake (it doesn't happen) | 108.6 / 631 ms | 13.0 / 29.3 ms |

Memory of that build (Janus and the libraries included): high work RAM 535 KB of code, 24 KB of constants, 398 KB of state and 64 KB of stack; low,
91 KB of constants and 210 KB of heap. A monster is 96 bytes.

## The logic and the picture together

The `game` disc (level 4, at most 100 monsters, 80 of the level's and 20 put around the hero), 26-12-2026 (`game3.txt`). `game/view.c` and
`game/scene.cpp` have changed since, and this disc has only been built again. The 12 sums are the PC's (`s-pc100.txt`): the picture changes nothing.

| Scene, 10 s each but the last, 2 s | Frames a second | A tick: mean / worst | Frames in 2 fields | Things shown: mean / most |
|---|---|---|---|---|
| The level, 80 monsters, the hero walking | 29.7 | 6.5 / 15.0 ms | 293 of 297 | 5 / 6 |
| 100 monsters, 20 around the hero | 29.3 | 9.2 / 22.3 ms | 281 of 293 | 17 / 18 |
| The same, all awake | 29.4 | 9.3 / 21.8 ms | 56 of 58 | 17 / 17 |

The master waited 14 to 20 ms of each 33. Before the tick and the pictures went at once it was 26.3 ms in the second scene (`game1.txt`).

## The picture alone

The `measure` disc (`src/main.c`), 480 fields a phase, on the shareware's Skeleton King map.

| | 9 characters | 14 characters (19 at most) |
|---|---|---|
| Master CPU, mean of a 16.7 ms field (`second-run.sci`) | 6.8 ms | 9.0 ms |
| VDP1 drawing, worst | 1.5 ms | 2.5 ms |

It does not hold 60: 480 pictures took 508 and 509 fields, some 8 of the extra ones the timing's own and the other 20 the light's changes,
12.3 ms each. Spreading the change over 4 fields was worse (`third-run.sci`: 534 and 553 fields).

## The art in memory

A full level (`tools/memory.py`): monsters 3.0 to 4.3 MB as they are, 1.5 to 2.5 MB packed by direction; the hero with one weapon 1.6 MB, packed
1.0; objects 0.2 MB and the spells found 0.65 MB, packed; the cathedral's blocks 0.74 MB. The shareware's art packed frame by frame
([art-format.md](art-format.md)) is 3.9 MB, 60 % of its size.

## Not measured

- **The console's memory times.** The emulator reads 32 KB of low work RAM and of the cartridge faster than of high work RAM (767 us against
  1,325), which can't be: it doesn't charge those reads. The real figures are higher.
- The logic with more than one level and hero: one cathedral level, a warrior, no spells cast and no golem.
- The art of the levels and classes the shareware doesn't have.
- The light through the walls: in the game a wall takes its tile's.
- One run of the first disc ended in an emulator error between frames 1300 and 1500, and one of the `game` disc with code 8F as it began to load
  the art. The same discs ran to the end when run again.
- The picture against the original's, dot by dot: looked at, not compared.
