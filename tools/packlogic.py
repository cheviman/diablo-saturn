"""
	Name:         packlogic.py
	Description:  The files the game's logic reads, in blocks for logic/assets.cpp: what is read each time a level is made
	              (LOGIC.BIN) and the tables read once at the start (TABLES.BIN).
	              Usage: py -3.14t packlogic.py <DevilutionX> <extracted folder> <out LOGIC.BIN> [<out TABLES.BIN>]
	              Without the last one everything goes in the first.
	Version:      0.2.0
	Created:      26-12-2026
	Modified:     26-12-2026
	Author:       Sebastian Toyos
"""

import os
import struct
import sys

if len(sys.argv) not in (4, 5):
	sys.exit("usage: packlogic.py <DevilutionX> <extracted folder> <out LOGIC.BIN> [<out TABLES.BIN>]")


def gather(root, inside, ends):
	found = {}
	for folder, _, names in os.walk(os.path.join(root, inside)):
		for name in names:
			if name.endswith(ends):
				path = os.path.join(folder, name)
				with open(path, "rb") as file:
					found[os.path.relpath(path, root).replace("\\", "/").lower()] = file.read()
	return found


# Every class's tables stay: LoadClassesAttributes reads each class of classdat.tsv, the shareware's or not.
tables = gather(os.path.join(sys.argv[1], "assets"), "txtdata", (".tsv",))
files = {}
for inside, ends in (("levels/l1data", (".sol", ".til", ".min", ".dun", ".amp")), ("levels/towndata", (".sol", ".til", ".min", ".dun")),
		("monsters", (".trn",))):
	files.update(gather(sys.argv[2], inside, ends))
# The town by tiles of the map, and what each is on it: DevilutionX's own. InitTown and InitAutomap read them.
files.update(gather(os.path.join(sys.argv[1], "assets"), "levels/towndata", ("automap.dun", "automap.amp")))
# InitTowners reads its tables each time the hero comes to the town.
files.update(gather(os.path.join(sys.argv[1], "assets"), "txtdata/towners", (".tsv",)))


LEVELS_NOT_THERE = ("/sklkng1.dun", "/sklkng2.dun", "/skngdo.dun", "/vile1.dun", "/vile2.dun", "/banner1.dun", "/banner2.dun")


def cursors():
	"""The items' pictures as CLX with no dots: the logic asks only how large each one is."""
	cel = open(os.path.join(sys.argv[2], "data/inv/objcurs.cel"), "rb").read()
	widths = [int(w) for w in open(os.path.join(sys.argv[1], "assets/data/inv/objcurs-widths.txt")).read().split()]
	count = struct.unpack_from("<I", cel)[0]
	offsets = struct.unpack_from("<%dI" % (count + 1), cel, 4)
	sprites = []
	for i in range(count):
		at, end, dots = offsets[i] + struct.unpack_from("<H", cel, offsets[i])[0], offsets[i + 1], 0
		while at < end:
			run = cel[at]
			at += 1
			dots += 256 - run if run >= 0x80 else run
			at += 0 if run >= 0x80 else run
		assert dots % widths[i] == 0, i
		sprites.append(struct.pack("<3H", 6, widths[i], dots // widths[i]))
	places = [4 + 4 * (count + 1) + 6 * i for i in range(count + 1)]
	return struct.pack("<%dI" % (count + 2), count, *places) + b"".join(sprites)


files["data/inv/objcurs.clx"] = cursors()


def write(path, files):
	names = sorted(files, key=lambda n: n.encode())
	at = 4 + len(names) * 12
	entries, body = b"", b""
	for name in names:
		text = name.encode() + b"\0"
		text += bytes(-(at + len(body) + len(text)) % 16)
		place = at + len(body)
		body += text
		entries += struct.pack(">3I", place, at + len(body), len(files[name]))
		body += files[name]
	data = struct.pack(">I", len(names)) + entries + body
	with open(path, "wb") as file:
		file.write(data)
	# Read back: every name in order, with its bytes.
	with open(path, "rb") as file:
		data = file.read()
	assert struct.unpack_from(">I", data)[0] == len(files)
	for i, name in enumerate(names):
		place, start, size = struct.unpack_from(">3I", data, 4 + 12 * i)
		assert data[place:data.index(b"\0", place)].decode() == name and data[start:start + size] == files[name], name
	print("%s: %d files, %d bytes, read back" % (os.path.basename(path), len(names), len(data)))


if len(sys.argv) == 5:
	# The tables no code reads: the *-unused ones.
	# Nor the played game which blocks a piece has (game/view.c's files say it), or the maps of levels that the shareware hasn't.
	write(sys.argv[3], {name: data for name, data in files.items() if not name.endswith((".min",) + LEVELS_NOT_THERE)})
	write(sys.argv[4], {name: data for name, data in tables.items() if not name.endswith("-unused.tsv")})
else:
	write(sys.argv[3], {**files, **tables})
