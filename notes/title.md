# The title screen (game/title.h)

Disc: `B=build-title sh tools/disc.sh title_disc ...`. Data: `py -3.14t -I tools/packtitle.py` (`--show` writes out/title/*.png
from TITLE.BIN, `--build` with it remakes the file first).

## What it shows
- NBG0, 1024 x 512 bit map of 256 colours: title.pcx's rows 12 to 303, black below. The credit line is left out.
- VDP1 (8 bits a dot, double-density interlace): the logo (546 x 215 of its 550 x 216, two characters of 280 and 272 dots), the
  words (42-00 in goldui.trn, SHAREWARE in 24-00 with grayui.trn) and the focus42.pcx pentagrams.
- Logo and pentagrams step every 4 fields. The menu is CONTINUE, NEW GAME and OPTIONS, the first only with a saved game. Fades are the VDP2's colour offset (layer2d's fade.h).

## TITLE.BIN (434480 bytes), big-endian
Header (place of everything on the screen), 12 sprites (place, width, height), 17 blocks (place, packed, size: picture, words,
15 logo frames), 2 x 256 colours, then the LZ4 blocks. Packed: picture 57595, words 11041, logo 364459.

## Memory
- The options' page: the picture is darkened by colour offset B, the logo isn't drawn, and each line is a 440-dot sprite that the CPU
  writes in the logo's two places. The letters are in TITLE.BIN, one block, and stay on the heap while the title is up: ASCII's and, of
  Latin-1's, the ones Spanish has.
- The menu's three words are there in both languages, and the pentagrams' places too, since the Spanish ones are longer.
- Cartridge (the 2 MB given): the 15 frames from the start, 1,780,200 bytes (118,680 each); the file at the end, unpacked in
  place (tools/packtitle.py's place_check()).
- VDP2: the bit map's first 448 rows (0x70000), colour RAM 0 to 511. The back screen's word at 0x7FFFE is not written.
- VDP1: two logo frames, the words and pentagrams, 16 commands.

## Leaving
Screens off, sprite priorities and NBG0's 0, the sprites' colour offset in colour RAM back to 0, colour offset off, the cycle
patterns all the CPU's, the bit map cleared. Display on/off (TVMD) and the back screen are not touched: view_start() counts on
user_init()'s.

## Measured
On the PC (26-12-2026): the composer's three pictures (out/title/); Janus's bcl_lz4.c over _load()'s layout in the cartridge, 17
blocks, no failures; Janus's plane_banks_work_out(), both sets fed (bit map: 44FFFFFF in the four banks; no screen: every timing
the CPU's); packing with 1 thread and with 16 gives the same bytes.

//? Not run, in the emulator nor on a console: the machine stayed full for the 40 minutes waited. Unknown: the picture on the
screen, the pad, how long it takes to load, how long a logo frame's copy takes (title.c prints both). The run that is left, after
the build, from the project's folder (out/title/run[ab].json press DOWN at frame 1500 and, in b, START at 1600):

	B=build-title DISC=title py -3.14t -u tools/crash.py 1580 title/a --input out/title/runa.json
	B=build-title DISC=title py -3.14t -u tools/crash.py 1750 title/b --input out/title/runb.json

a.png should show NEW GAME chosen; b.png a dark green screen, and b.sci `chosen: new game`.
