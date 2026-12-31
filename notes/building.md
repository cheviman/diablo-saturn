# Building

Built and run on Windows, with Git Bash and, for the controls on the PC, WSL. The game's data is never in the repository: `upstream/`, `data/`,
`out/`, `janus/` and the build folders are all ignored.

## What it needs

- [CMake](https://cmake.org/) 3.21 or later (Windows's own, in `C:\Program Files\CMake`), Ninja and Git Bash.
- Python 3.14 (`py -3.14t`, the free-threaded one) with Pillow.
- Janus and its SH-2 toolchain, below.
- The shareware's `spawn.mpq`
  ([download](https://github.com/diasurgical/devilutionx-assets/releases/latest/download/spawn.mpq)).

## Janus

From [saturn-fullset](https://github.com/cheviman/saturn-fullset), `main` at `88c984285` or later. Build its toolchain, SDK and host tools as its
[sdk/README.md](https://github.com/cheviman/saturn-fullset/blob/main/sdk/README.md) says, and install all of it into `janus/` here, with a
copy of the toolchain:

    cmake --install <saturn-fullset>/build/sdk --prefix <here>/janus
    cmake --install <saturn-fullset>/build/tools --config Release --prefix <here>/janus

`JANUS=<folder>` takes an install that is elsewhere. After changing Janus, delete the build folder first: ninja does not see that its libraries are
others.

## The sources and the data

    git clone https://github.com/cheviman/diablo-saturn
    cd diablo-saturn
    git clone https://github.com/diasurgical/devilutionx upstream/devilutionx
    git -C upstream/devilutionx checkout 7215ce74272650e14a5250b7ab42360d8629c010

Put `spawn.mpq` in `data/`.

## The disc to play

In Git Bash, from the project's folder, in this order:

    py -3.14t -I tools/mpq.py data/spawn.mpq upstream/devilutionx data/spawn
    py -3.14t tools/packlogic.py upstream/devilutionx data/spawn data/disc/LOGIC.BIN
    py -3.14t tools/packlogic.py upstream/devilutionx data/spawn data/disc/LOGIC2.BIN data/disc/TABLES.BIN
    py -3.14t tools/make_fast.py
    py -3.14t tools/make_play.py && py -3.14t tools/make_ui.py
    py -3.14t -I tools/packart.py data/spawn upstream/devilutionx data/disc/art
    LEVEL=0 sh logic/ui-pc.sh        # in WSL: packui.py takes a picture it makes
    py -3.14t tools/packlang.py      # says which texts have no Spanish
    py -3.14t -I tools/packtitle.py
    py -3.14t -I tools/packstill.py
    py -3.14t tools/packui.py
    py -3.14t -I tools/packsound.py data/spawn.mpq upstream/devilutionx data/disc/sound
    py -3.14t -I tools/packcut.py data/spawn data/disc
    B=build-next sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2

`JOBS=<n>` compiles fewer files at once than 14. `tools/padart.py` is run again only when the CONTROLS page's pad changes: it draws it and writes
`game/padart.h`.

## The other discs

    py -3.14t tools/pack.py data/spawn data/disc                                   # the picture alone's data
    B=build-hot sh tools/disc.sh logic_disc -DLOGIC_FAST=ON -DLOGIC_HOT=-O2       # the logic alone
    B=build-game sh tools/disc.sh game_disc -DLOGIC_FAST=ON -DLOGIC_HOT=-O2       # both

## The checks

The scripts that drive a disc in the emulator (`tools/crash.py`, `drive.py`, `cost.py`, `film.py`, `tests/play/drive-*.sh`, `tests/sound/*.py`)
use [chevoz](https://github.com/cheviman/saturn-chevoz) through a harness that is in another project of ours, expected beside this folder
(`../sonic2-saturn`). Without it they don't run.

The ones on the PC, in WSL:

    sh tests/path_same.sh            # the faster path finder gives the original's paths
    sh tests/play/replay.sh          # the PC plays a disc's recorded pads and has to give its sums
    sh tests/play/actions.sh         # what a mouse did, by the pad

For the discs that say or play things by themselves:

    B=build-pad sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2 -DPLAY_SAY=ON      # for the drive-*.sh
    mkdir -p out/pads && py -3.14t -I tools/pads.py tests/play/hunt.txt 1500 out/pads/PADS.BIN
    B=build-play sh tools/disc.sh play_disc -DPLAY_UI=ON -DLOGIC_HOT=-O2 -DPLAY_SAY=ON -DPLAY_LEVEL=2 -DPLAY_PADS=out/pads/PADS.BIN

`sh tools/mednafen.sh <name> <disc's folder> <its .cue> 60`, in WSL, shows that a disc boots in Mednafen too.
