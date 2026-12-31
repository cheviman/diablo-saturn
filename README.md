# diablo-saturn

[![Made with Janus](https://img.shields.io/badge/Sega_Saturn-made_with_Janus-2b4c9b)](https://github.com/cheviman/saturn-fullset)
[![Tested on chevoz](https://img.shields.io/badge/tested_on-chevoz-e07a1f)](https://github.com/cheviman/saturn-chevoz)

The shareware part of Diablo on the Sega Saturn: the game logic of [DevilutionX](https://github.com/diasurgical/devilutionx) on
[Janus](https://github.com/cheviman/saturn-fullset), our open SDK, at 640 x 448 with a HUD made for the pad. It is a free fan project,
not affiliated with nor endorsed by Blizzard Entertainment or SEGA. **Blizzard's data is not here**: you bring your own `spawn.mpq`,
and a tool for Windows makes the disc with it.

## Version 1.0-shareware

In it:

- Tristram, with its people and shops, and levels 1 and 2 of the cathedral.
- The warrior.
- Inventory, character, spells, quests and map, all from the pad, with your choice of what each button does.
- Music and sound effects.
- Saving in the console's internal memory: about 1.5 KB.
- English and Spanish. The voices are in English.

Not in it: the rest of the game. A later version will use the files of Diablo 1.09, the one GOG sells.

## What you need

- The **4 MB RAM cartridge**. With none, or with the 1 MB one, the game says so and does not start.
- `spawn.mpq`, the data of the Diablo shareware.
- Windows 10 or 11, 64 bits, to make the disc. Nothing has to be installed.
- Something that runs Saturn discs: an emulator with your own BIOS, or a console with an optical drive emulator or a burned CD.

## Play it

1. Get `spawn.mpq` from [the DevilutionX project's page](https://github.com/diasurgical/devilutionx-assets/releases/tag/v5).
2. Download `diablo-saturn-1.0-shareware-win64.zip` from the [releases](https://github.com/cheviman/diablo-saturn/releases) and unzip it whole.
3. Open `Diablo Saturn.exe`. If Windows says that it protected your PC: More info, Run anyway.
4. Drop `spawn.mpq` on its window, or choose it, and press **Make the disc**. The folder `Diablo` opens at the end.
5. Open `Diablo.cue` in an emulator with the 4 MB RAM cartridge on, or copy the whole folder `Diablo` to `SAROO/ISO`.

The disc has Blizzard's data in it: it is yours alone, don't share it.

## The pad

These are the buttons as they come. OPTIONS changes all but the directions and START.

| Pad | What it does |
|---|---|
| Directions | walk; move in the windows |
| A | hit, talk, use what is in front; in a shop, take the line |
| B | open doors and chests, pick up; in a shop, go back |
| C | cast the chosen spell |
| X / Y | drink a life / mana potion from the belt |
| Z | inventory |
| R | swap the ready spell with the one before |
| L, held | hit without taking a step |
| L + R, L + Z, L + C | spell book, quests, spell to use |
| L / R, with a window open | previous / next section: inventory, character, spells, quests, map |
| B, or Z in the inventory | close the window |
| START | pause; after dying, back to town |

## What to expect

The figures are from [chevoz](https://github.com/cheviman/saturn-chevoz), our emulator; [notes/measured.md](notes/measured.md) says how
each was taken.

- **It has not been run on a real console yet.**
- A level takes 20 to 30 seconds to load.
- 29 to 30 pictures a second in town and in the fights measured, 27.6 in the most crowded one.
- A level has at most 100 monsters, where the original allows 200.
- Gold can't be split, and you can't choose the hero's name.
- The game stops for about 0.9 s when the hero changes weapon.
- A load brings you back to town with your hero and quests; the levels are built again, monsters and all.

## Reporting a fault

Open an [issue](https://github.com/cheviman/diablo-saturn/issues) with: what you ran it on (the emulator and its version, or the console and
how the disc was loaded), what you did, what you saw, and a picture if you have one. Don't attach the disc or the game's files.

## Build

The sources build with Janus from [saturn-fullset](https://github.com/cheviman/saturn-fullset) (commit `88c984285` or later) and DevilutionX at a
fixed commit. The steps are in [notes/building.md](notes/building.md), how it works in [notes/how-it-works.md](notes/how-it-works.md).

## Credits and licence

This repository is under DevilutionX's [Sustainable Use License 1.0](LICENSE.md): free of charge, for non-commercial use, with its notices
kept. **DevilutionX's code has been modified** for the Saturn (`patches/`). Who made what is in [CREDITS.md](CREDITS.md), and the changes of each
version in [CHANGELOG.md](CHANGELOG.md).

Diablo is Blizzard Entertainment's. Sega Saturn is SEGA's.
