"""
	Name:         packcut.py
	Description:  The pictures of the levels' loading, CUT0.BIN (a new game), CUT1.BIN (a dungeon's level) and CUT2.BIN (the town), from the
	              shareware's cutstart, cutl1d and cuttt: py -3.14t -I tools/packcut.py data/spawn data/disc
	              Big-endian: u32 magic "DCUT", u16 the bar's top line, u16 its colour, 256 u16 colours, and the dots, none of them 0, in four
	              pieces of 320 x 224: the VDP1 takes a sprite's lines one after the other. Of the original's 480 lines, the 32 away
	              from the bar are left out.
	Version:      0.2.0
	Created:      26-12-2026
	Modified:     31-12-2026 (0.2.0: a function, for make_disc.py)
	Author:       Sebastian Toyos
"""
import os
import struct
import sys

WIDTH, LINES, SHOWN = 640, 480, 448
# interfac.cpp's: which picture, its first line here, and BarPos and BarColor.
CUTS = (("cutstart", LINES - SHOWN, 421, 43), ("cutl1d", 0, 37, 138), ("cuttt", LINES - SHOWN, 421, 43))


def read(spawn, name):
	with open(os.path.join(spawn, "gendata", name), "rb") as file:
		return file.read()


def rows(cel):
	at, end = struct.unpack_from("<2I", cel, 4)
	dots = bytearray()
	while at < end:
		run = cel[at]
		at += 1
		if run >= 128:
			dots += bytes(256 - run)
		else:
			dots += cel[at:at + run]
			at += run
	assert len(dots) == WIDTH * LINES
	return [dots[y * WIDTH:(y + 1) * WIDTH] for y in reversed(range(LINES))]


def pictures_write(spawn, disc):
	for number, (name, first, bar, colour) in enumerate(CUTS):
		palette = read(spawn, name + ".pal")
		palette = [palette[i:i + 3] for i in range(0, 768, 3)]
		near = min((i for i in range(1, 256) if i != 254), key=lambda i: sum((a - b) ** 2 for a, b in zip(palette[i], palette[0])))
		lines = rows(read(spawn, name + ".cel"))[first:first + SHOWN]
		dots = b"".join(line[x:x + WIDTH // 2] for y in (0, SHOWN // 2) for x in (0, WIDTH // 2) for line in lines[y:y + SHOWN // 2])
		dots = dots.replace(b"\0", bytes([near]))
		# 254 is the VDP2's shadow code in a sprite of 8 bits (ST-058-R2 section 14.1).
		beside = min((i for i in range(1, 256) if i != 254), key=lambda i: sum((a - b) ** 2 for a, b in zip(palette[i], palette[254])))
		dots = dots.replace(b"\xFE", bytes([beside]))
		colours = [0x8000 | (b >> 3) << 10 | (g >> 3) << 5 | r >> 3 for r, g, b in palette]
		data = struct.pack(">4s2H256H", b"DCUT", bar - first, colour, *colours) + dots
		with open(os.path.join(disc, "CUT%d.BIN" % number), "wb") as file:
			file.write(data)
		print("CUT%d.BIN: %s, %d bytes, 0 is %d, %s for %s" % (number, name, len(data), near, tuple(palette[near]), tuple(palette[0])))


if __name__ == "__main__":
	pictures_write(sys.argv[1], sys.argv[2])
