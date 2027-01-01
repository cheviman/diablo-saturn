# Credits

This is a free fan project. It is not affiliated with nor endorsed by Blizzard Entertainment or SEGA. Diablo is a trademark of Blizzard
Entertainment, Inc.; Diablo, its art, sounds, music and texts are Blizzard's. The game's files are not in this repository; its art is seen only in
the README's screenshots (`docs/pictures/`). Sega Saturn is SEGA's.

## Modified software

**This project contains and builds a modified version of DevilutionX.** The changes are in `patches/`, applied over DevilutionX commit
`7215ce74272650e14a5250b7ab42360d8629c010` for the Sega Saturn, with the sources in `logic/` and `game/` beside them. They are not part of
DevilutionX, and its team does not support them.

## The game

- [DevilutionX](https://github.com/diasurgical/devilutionX): the game's logic, its tables, its fonts and other assets. Thanks to
  [everyone who worked on it](https://github.com/diasurgical/devilutionX/graphs/contributors). Sustainable Use License 1.0
  ([LICENSE.md](LICENSE.md)).
- [Devilution](https://github.com/diasurgical/devilution#credits), the reconstruction of the original that DevilutionX grew from.
- The Spanish translation is DevilutionX's (`Translations/es.po`), by Emiliano Augusto Gonzalez, Mad-Soft and Rodrigo Vegas Sánchez-Ferrero.
  The words this port adds or changes are its own (`tools/packlang.py`).

## The Saturn side

- [Janus](https://github.com/cheviman/saturn-fullset), our open SDK for the Sega Saturn: the picture, the loading, the sound, the pad and the
  saves. MIT, Copyright (c) 2026 Sebastian Toyos.
- [libyaul](https://github.com/yaul-org/libyaul), which Janus's base library comes from. MIT, Copyright (c) 2012-2023 Israel Jacquez and its
  contributors.
- [picolibc](https://github.com/picolibc/picolibc), the C library. BSD and other permissive licences, in its `COPYING.picolibc`.
- GCC's libgcc and libstdc++, under GPL 3 with the GCC Runtime Library Exception.
- [tl::function_ref](https://github.com/TartanLlama/function_ref) by Simon Brand, CC0, as DevilutionX carries it.

## The tools that make the disc

- The reading of the MPQ's "implode" compression (`tools/mpq.py`) is written again from the format as Mark Adler's `blast` (zlib, contrib)
  describes it.
- The change of the sounds' sampling rate (`tools/mp3.py`) follows the filter of FFmpeg's libswresample, written again in Python. The MP3 decoder
  there follows ISO/IEC 13818-3.
- [Pillow](https://python-pillow.org/), used by the packers.

The Windows package also carries [Python](https://www.python.org/) 3.14 with Tcl/Tk and the libraries that come with it (libffi, libtommath, zlib),
and Pillow. Their licences are in its `licenses` folder, with Janus's, libyaul's, picolibc's and this project's.

## This port

Sebastian Toyos (ChevimanPorts). The ChevimanPorts picture (`art/chevimanports.bmp`) is his.

RetroNimrods tested 1.0-shareware on a real Saturn and told what was wrong with it.
