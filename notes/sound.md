# The sound

`game/sound.c` (`game/sound.h`), `tools/packsound.py`, `tests/sound/`. The files are made on the player's computer:

	py -3.14t -I tools/packsound.py data/spawn.mpq upstream/devilutionx data/disc/sound

## Choices

- **Music: CD audio**, tracks 2 to 4 (town, dungeon, intro): the shareware has no other. No CPU time, no sound RAM, no work
  RAM. A stream (`codec/stream.h`) of 22,050 Hz mono QOA would take some 2.5 ms of the master each 1/30 s (its header's 30 % for
  44,100 Hz stereo, a quarter), 11,025 Hz mono 1.2 ms, and 14 KB of work RAM. The price: a read of the disc stops the music,
  and it starts again from the track's start (`sound_level` at its end, `sound_tick` within a second of any other read).
- **Effects: 8-bit signed PCM** at 11,025, 8,010 or 5,512 Hz, each scaled to full range with the TL that brings it back, silence
  cut off both ends.
- **A monster's second variants** go to sound RAM only while there is room: all of them for 4 kinds, few or none for 8, and
  then a second variant plays the first.

## Formats (big-endian)

`SFX.BIN`: `DSFX`, u16 entries, u16 zero; the entries, by id: u16 SfxID, u16 FNS, u32 place in the data, u16 samples, s8 OCT,
u8 TL; the data. Several ids may share a place (the items by material).

`<KIND>.SND`, the last part of `MonsterData::soundPath()` (`ZOMBIE.SND`): `DMON`, u32 bytes of first variants, u32 of second;
8 entries (attack 0, 1, hit 0, 1, death 0, 1, special 0, 1): u32 place in the data, u16 samples (0: none), u16 FNS, s8 OCT,
u8 TL, u16 zero; the data, all first variants and then all second.

## Sound RAM

| From | Bytes | What |
|---|---|---|
| 0 | some 11,400 | Janus's driver |
| after it | 286,000 | `SFX.BIN`'s samples: 50, for 79 ids |
| after them | what is left, some 226,000 | the level's monsters: the 8 largest kinds' first variants are 197,976 |

12 voices on slots 0 to 11; 16 and 17 are the CD's. TL = the sample's own + 16 (6 dB, so that voices together don't clip) +
DevilutionX's volume / 24. Pan: DIPAN, 3 dB a step for each 900 of DevilutionX's.

Left out for room: the hero's `Warrior23`, `27`, `34`, `46`, the cauldron's and the goat shrine's sounds, reading a book, the
spells trap disarm, teleport and stone curse, the cows. The shareware has no sound for a level gained.

## Measured

The test disc in chevoz (`py -3.14t -u -I tests/sound/run.py`), each recorded sound against the original decoded from the
MPQ and brought to the sample's rate; the control is the same search with another sound.

| | |
|---|---|
| 28 sounds alone, both rates | correlation 0.931 to 1.000 (the control 0.18 at most), heard about 1 ms after the frame |
| Volume | 6 dB under the original (the headroom); -1280 gives 20 dB less; pan all the way, 21 dB less on the far side |
| Music | correlation 1.000 (control 0.11 at most), -6 dB, starting 0.02 s after it was asked for, the same lag 4 s later |
| Music restarted | heard again after `sound_level()` and after a read of the program's own that it wasn't told of (the latter 0.05 s after) |
| `sound_tick`, mean / worst | 29 to 47 us / 0.39 ms; 0.72 ms in the phase with the program's read and the restart |
| `sound_play`, `sound_monster`, worst | 0.12 ms |
| `sound_start`; `sound_level` with 4 kinds, with 8 | 1.6 s; 1.2 s, 1.5 s (the emulator's drive) |
| 8 kinds | all first variants loaded and right, 28 of the 32 second variants left out; no command refused |
| Clipping | 90 samples (about 1 ms) in the test's burst, 12 voices started in one frame; nowhere else |

## Inside the game

The fight on level 2 (a `play` disc with `-DPLAY_LEVEL=2 -DPLAY_PADS=out/pads/hunt/PADS.BIN -DPLAY_SOUND_SAY=ON` in `build-snd`), recorded
and compared by `B=build-snd py -3.14t -u -I tests/sound/game.py`, 27-12-2026:

- 347 sounds asked for, of 25 kinds. 333 are found within 40 ms of the asking, their correlation 0.716 on average with everything else
  sounding at once; the same search with another sound finds 111 there by chance, 0.192.
- The hero's 133 steps are thuds under the music's drums: with the track taken out of the recording their correlation is 0.99 (the median).
- The 14 that aren't found (11 are steps, of 91 ms) all have another sound within some frames of them. Taken as covered by it, which the
  recording can't tell from not played.
- Music: 0.955 against the dungeon's track, starting 0.02 s after it was asked for (the control 0.04).
- No sample at full scale: the peak is 0.82.

## Across a read of the disc

The hero's other weapon is another file, read in the middle of the game (`HeroLookCheck()`, `game/scene.cpp`), and the read takes the
drive from the music. `sound_disc_take()` before it keeps the place, `sound_disc_give()` after it plays the rest of the track from there,
and `sound_tick()` has the whole track repeat after that once the drive plays (Janus's `cd_block_cdda_place_*()`,
https://github.com/cheviman/saturn-fullset/issues/1092). A read that the sound wasn't told of still has the track start over, within a second.

`tests/sound/goes_on.py` over a `play` disc that changes the sword twice in the town (`tests/play/wear2.txt`), 27-12-2026, each place
compared with the track's own samples:

| | Now | Before (the control) |
|---|---|---|
| First change | cut at 3.74 s of the track, goes on 0.03 s from there | starts over |
| Second change | cut at 10.85 s, goes on 0.02 s from there | starts over |
| No music for | 0.64 s | 0.90 s |
| The track's end | begins again 2.03 s after it | the same: the 2 s before the next track on the disc |

//? The second play leaves the pickup where it is by bit 7 of the play mode, which no console has been asked: one that ignored it would
start the track over.

//? Not run on the console: the drive's times, the order of the CD's channels and the SCSP's handling of the FNS bits a negative
octave shifts out (at first 8,000 Hz, FNS 462, played at 7,967 in chevoz; the packer uses FNS 464, 8,010 Hz, which has none).
