# Diablo, on a Sega Saturn

[![Made with Janus](https://img.shields.io/badge/Sega_Saturn-made_with_Janus-2b4c9b)](https://github.com/cheviman/saturn-fullset)
[![Tested on chevoz](https://img.shields.io/badge/tested_on-chevoz-e07a1f)](https://github.com/cheviman/saturn-chevoz)

<p align="center"><img src="docs/pictures/title.jpg" width="720" alt="The title screen: Diablo in flames, New Game and Options"></p>

Stay a while and listen. Diablo came out thirty years ago and the Saturn never got it, so here it is: Tristram, the red light coming out of the
cathedral's door, and the first two levels under it. It's the shareware, it's free, and you play it with the pad from the couch.

It runs in the Saturn's high resolution, 640 x 448, with the original art at its real size. Underneath is the game logic of
[DevilutionX](https://github.com/diasurgical/devilutionx), and everything on the Saturn's side goes through
[Janus](https://github.com/cheviman/saturn-fullset), our open SDK.

<table>
<tr>
<td width="50%"><img src="docs/pictures/cathedral.jpg" alt="The hero in front of the cathedral, its red light on the grass"></td>
<td width="50%"><img src="docs/pictures/fight.jpg" alt="The hero surrounded by skeletons"></td>
</tr>
<tr>
<td>You know you shouldn't go in.</td>
<td>Told you.</td>
</tr>
</table>

**Blizzard's files are not included.** You bring the shareware's `spawn.mpq`, which is free to download, and a small Windows tool makes the disc
with it. [Here is how](#play-it).

## What's in 1.0.1-shareware

The warrior, the town with its people and shops, and levels 1 and 2 of the cathedral, with music, sound and your game saved in the console's
memory. The whole save takes about 1.5 KB.

The PC's HUD was made for a mouse and the Saturn has a pad, so we made another one. The orbs stay, with the statues holding them. Inventory,
character, spells, quests and map are one button away from each other, and you choose what each button does on a drawing of the controller.

It also speaks Spanish: all the text, with the voices in English.

<table>
<tr>
<td width="50%"><img src="docs/pictures/inventory.jpg" alt="The inventory in Spanish, with its five sections above"></td>
<td width="50%"><img src="docs/pictures/controls.jpg" alt="The buttons' screen in Spanish, with the Saturn's pad"></td>
</tr>
<tr>
<td>A sword, a shield, a club and two potions. Good luck.</td>
<td>Don't like where a button is? Move it.</td>
</tr>
</table>

The rest of the game isn't here yet. It comes later, with the files of Diablo 1.09, the one GOG sells, so keep your copy at hand.

## What you need

- The **4 MB RAM cartridge**. With none, or with the 1 MB one, the game says so and does not start.
- `spawn.mpq`, the data of the Diablo shareware.
- Windows 10 or 11, 64 bits, to make the disc. Nothing has to be installed.
- Something that runs Saturn discs: an emulator with your own BIOS, or a console with an optical drive emulator or a burned CD.

## Play it

1. Get `spawn.mpq` from [the DevilutionX project's page](https://github.com/diasurgical/devilutionx-assets/releases/tag/v5).
2. Download `diablo-saturn-1.0.1-shareware-win64.zip` from the [releases](https://github.com/cheviman/diablo-saturn/releases) and unzip it whole.
3. Open `Diablo Saturn.exe`. If Windows says that it protected your PC: More info, Run anyway.
4. Drop `spawn.mpq` on its window, or choose it, and press **Make the disc**. The folder `Diablo` opens at the end.
5. Open `Diablo.cue` in an emulator with the 4 MB RAM cartridge on, or copy the whole folder `Diablo` to `SAROO/ISO`.

The disc has Blizzard's data in it: it is yours alone, don't share it.

Then spend your hundred gold coins at Griswold's, and go down.

<p align="center"><img src="docs/pictures/level-2.jpg" width="720" alt="Level 2 of the cathedral, a fight inside a room of arches"></p>

## The pad

These are the buttons as they come. OPTIONS changes all but the directions and START.

| Pad | What it does |
|---|---|
| Directions | walk; move in the windows |
| A | hit, where you press or the hero faces; talk; in a shop, take the line |
| B | open doors and chests, pick up, talk; in a shop, go back |
| C | cast the chosen spell |
| X / Y | drink a life / mana potion from the belt |
| Z | inventory |
| R | swap the ready spell with the one before |
| L, held | hit without taking a step |
| L + R, L + Z, L + C | spell book, quests, spell to use |
| L + START | the map over the game, on and off |
| L / R, with a window open | previous / next section: inventory, character, spells, quests, map |
| Z, in the character's window | the inventory beside it, both at once |
| B, or Z in the inventory | close the window |
| START | pause; after dying, back to town |

With "Find the target by itself" on, in OPTIONS, A looks for a monster instead, the one that way first, and the hero walks up to it and hits it.
It comes off. Spells always look for their target.

## What to expect

The honest part. The figures are from [chevoz](https://github.com/cheviman/saturn-chevoz), our emulator; [notes/measured.md](notes/measured.md) says how
each was taken.

- **It runs on a real Saturn with a SAROO**, as RetroNimrods found out on the day after the release. A Fenrir with the RAM cartridge hasn't been
  tried yet: if you do, [tell me how it went](https://github.com/cheviman/diablo-saturn/issues).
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

This is a free fan project, not affiliated with nor endorsed by Blizzard Entertainment or SEGA. Diablo, and the art in the pictures above, is
Blizzard Entertainment's. Sega Saturn is SEGA's.
