# The game disc's art files

Big-endian, every part at a multiple of 4 bytes. Made by `tools/packart.py`, read by `game/`.

## `<NAME>.ART`: animations, each frame packed by itself

One file a monster folder (`ZOMBIE.ART`, `FALSPEAR.ART`, ... the folder's name, 8 letters at most), one a missile graphic, the
hero's, `HERO.ART`, `OBJECTS.ART`, `ITEMS.ART` and `TOWNERS.ART` (below).

	0   u32  magic, 0x44415254 ("DART")
	4   u32  the file's bytes
	8   u32  animations
	12  u32  where the dots' code lengths are (256 bytes, one a symbol, 0 = never used)
	16  u32  where the runs' code lengths are (256 bytes, the same)
	20  the animations' records, 16 bytes each:
	    char name[8]   padded with zeros
	    u32  where the animation is, from the file's start
	    u32  0
	An animation:
	    u16  width of the original's frame
	    u16  frames a direction
	    u16  directions: 8 or 1; in a missile's file, as many as the graphic has files
	    u16  0
	    then directions x frames records of 8 bytes, by direction and then by frame:
	    u32  where its bits start, from the file's start (a multiple of 2); two records may share them
	    u8   x        the box's left in the frame
	    u8   bottom   the rows under the box
	    u8   w        the box's width, a multiple of 8
	    u8   h        its height

The box is the frame's opaque part, its width taken up to a multiple of 8, its left moved back when it would pass the frame's right.
A frame with no opaque dot has w = 8, h = 1. (tools/pack.py's main() does the same for CL2.)

A frame's dots are the box's, from the top row down and from left to right, with no break between rows: w x h of them, as one line. They
are runs, each a symbol of the runs' code:

	0          the end (always there)
	1..127     that many transparent dots
	128..191   symbol - 127 dots follow, one symbol of the dots' code each
	192..255   symbol - 190 dots (2 to 65) of the one colour that follows, one symbol of the dots' code

The transparent dots before the end are left out. A dot's symbol is its palette index as it is in the original.

Both codes are canonical Huffman codes of 10 bits at most, one pair for the whole file: the symbols by length and then by value, codes
counted up from 0, as in deflate (RFC 1951 3.2.2). The bits go in from the highest of each 16-bit word down, a code's highest bit first.
A frame's bits are filled up with zeros to a whole word, and one word of zeros more follows.

## Which animations are in which file

- **Monsters:** `n w a h d s`, the CL2's last letter; a place of 0 where the monster hasn't one, or no monster of the folder asks for it
  (monstdat.tsv's `hasSpecial`: the zombie's `s`).
- **`HERO.ART`:** the warrior with sword and shield, `as aw at ht bl lm st wl dt`.
- **`HERO_<L>.ART`:** the dungeon's, a look `plrgfx/warrior/wl<l>/` (`N U S D B A M H T`, what is held): `as aw at ht lm fm qm bl
  dt`. `bl` has a place of 0 where the look can't block (only `D`, `H` and `U` have it). `dt` is `wln`'s in all of them.
- **`TOWN_<L>.ART`:** the town's, the same looks: `st wl`.
- **`OBJECTS.ART`:** an animation a `.cel` of `objects/`, its name.
- **`ITEMS.ART`:** the items lying on the floor, an animation a name of items.cpp's `ItemDropNames` that has its `.cel`, 96 wide.
- **`TOWNERS.ART`:** an animation a `.cel` of `towners/*/`, its name, the frames in the file's order (towners.tsv's `animOrder` says
  which is shown when). `cow` has 8 directions, the others 1. `priest8` is in no code: 96 wide is assumed, and it decodes.

Widths: towners.tsv's (cows 128, towners.cpp's), sprites.tsv's for the hero (the bow's attack 96). `wlb/wlbat.cl2`'s frame headers
are those of a picture 128 wide, but the picture is 96 wide (looked at).

## Missiles: `MISSILE1.ART` and `MISSILE2.ART`

Each graphic is an animation, its `name` in `assets/txtdata/missiles/missile_sprites.tsv` its name. `MISSILE1.ART` has what the first
levels' monsters and traps and a warrior's first spells show, always in the cartridge; `MISSILE2.ART` the rest, loaded where it fits (the
town). Rows with no name, and graphics with no file in the data, are in neither.

`directions` is the table's `numFrames`, a direction a CL2 file (`<name>.cl2` when it is 1, else `<name>1.cl2` to
`<name>N.cl2`), in that order, so a direction's number is `spritesForDirection`'s; `count` is the frames a direction, the most of
them; the width is the table's. `arrows` (NotAnimated) has 1 direction of 16 frames, the frame being the direction.

A direction with fewer frames repeats its last one's record up to `count`; the game's frame counts are `frameLength`'s. With the
shareware: `GUARD` directions 1 (14 of 15) and 2 (3); `ACIDBF` directions 1 to 8 and 11 to 15 (8 of 9); `ACIDPUD` direction 1
(4 of 9); `SKLBALL` direction 8 (8 of 16). Directions are numbered from 0 here.

## `L1.TIL` and `TOWN.TIL`: the cathedral's and the town's tiles

	0   u32  magic, 0x44544C31
	4   u32  pieces, the ordinary ones
	8   u32  blocks
	12  u32  where the micros are (32): (pieces + specials) x high x 2 u16, `kind << 12 | number`, 0 for none; number counts
	         from 1
	16  u32  where the blocks' places are: blocks + 2 u32 from the blocks' start; the first is a 0 for the number 0 that isn't used,
	         so that places[number] is that block's start, and one more at the end is the total
	20  u32  where the blocks are
	24  u32  high: pairs of blocks a piece, 5 in L1.TIL and 8 in TOWN.TIL
	28  u32  specials: the extra pieces after the ordinary ones, 8 in L1.TIL and 18 in TOWN.TIL

A piece is high x 2 micros, from the bottom pair up, left and then right. All of the .min file's pieces, not only one map's.

The specials are the frames of `l1s.cel` (the arches' upper part) and `towns.cel` (the trees' leaves), in their order: piece
`pieces + i` is frame i, and `dSpecial` - 1 is i. A frame is 64 wide, its bottom at the piece's bottom, its left at the tile's; it
is cut in 32x32 blocks of kind 1, and a block with nothing in it is 0. (DevilutionX, scrollrt.cpp: in the cathedral it is drawn
over its own tile; in the town the one of tile x-1, y-1 is drawn 32 dots higher than the tile being drawn.)

The kinds are the CEL's: 0 the 32x32 dots; 1 runs; 2 and 3 the triangles (31 rows); 4 and 5 the trapezoids (16 rows of triangle and
16 whole ones). All from the bottom row up, and the blocks as tools/pack.py's block_bytes() leaves them: the triangles without the
file's padding. Equal blocks (kind and bytes) are one. Each is at a multiple of 4.

## `SCREEN.BIN`, `SCREEN0.BIN` to `SCREEN5.BIN`: the colours and the panel

	0   u32  magic, 0x44534352
	4   u32  where the palettes are: 8 x 256 u16
	8   u32  where the lights are: 8 x 256 bytes
	12  u32  where the panel is: 80 x 16 cells of 64 bytes
	16  u32  the colour that stands for black

Palettes, lights, black and panel as tools/pack.py makes them for SCENE.BIN. `SCREEN.BIN` is from `l1.pal`; `SCREEN0.BIN` from
`town.pal` (the town is always fully lit: the same layout all the same); `SCREEN1.BIN` to `SCREEN5.BIN` from `l1_1.pal` to
`l1_5.pal`. Each stands alone, panel included.

## The logic's blocks: `LOGIC2.BIN` and `TABLES.BIN`

tools/packlogic.py's, the format logic/assets.cpp reads. `LOGIC2.BIN`: what is read each time a level is made (`l1data` and
`towndata`'s `.sol .til .dun`, the monsters' `.trn`, `objcurs.clx`), less the maps of levels that the shareware hasn't. `LOGIC.BIN`, the `logic`
and `game` discs', has those, the `.min` and the tables too. `TABLES.BIN`: `txtdata`'s `.tsv`, read once at the start,
without the `*-unused.tsv`; every class's, since LoadClassesAttributes reads each class of classdat.tsv.

## What of it stays in the cartridge

A dungeon level's files don't fit whole. `game/scene.cpp` reads `OBJECTS.ART` and the tiles whole, one after the other, and cuts each where it is:
`art_keep()` leaves the animations of the objects the level has, and `view_tiles_open()` the blocks of the pieces it has and of the open doors',
as many as fit in low work RAM and the rest packed at the file's start. The monsters go after. `tools/room.py` says what a level takes, from
the lines of `logic/pcstats.cpp`: over 24 games, level 1 is always the same six folders (1.88 MB), its objects 172 KB at the most and its
blocks 355 KB, of 422 and 735.
