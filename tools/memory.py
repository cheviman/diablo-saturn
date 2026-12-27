"""
	Name:         memory.py
	Description:  What a dungeon level takes: random sets of the shareware's monsters up to the game's budget, the hero, the
	              objects and the spells, as they are and packed by direction.
	              Usage: py -3.14t memory.py <extracted folder> <monstdat.tsv>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos

	//? Only the shareware's 9 monster folders are here. Those of the deeper levels are taken to cost the same bytes for each
	unit of the game's budget as the dearest and the cheapest of these.
"""

import csv
import glob
import os
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art

ROOT = sys.argv[1]
BUDGET = 4000	# monster.cpp: the sum of `image` a level takes


def sizes(files):
	raw = packed = 0
	for path in files:
		data = art.read(path)
		raw += len(data)
		if path.endswith(".cl2"):
			try:
				packed += sum(len(zlib.compress(b"".join(g), 9)) for g in art.cl2_groups(data))
				continue
			except Exception:
				pass
		packed += len(zlib.compress(data, 9))
	return raw, packed


image = {}
for row in csv.DictReader(open(sys.argv[2], encoding="utf8"), delimiter="\t"):
	folder = row["assetsSuffix"].replace("\\", "/").split("/")[0].lower()
	image.setdefault(folder, int(row["image"]))
rates = []
for folder in sorted(glob.glob(os.path.join(ROOT, "monsters", "*"))):
	name = os.path.basename(folder)
	files = glob.glob(os.path.join(folder, "*.cl2"))
	if name in image and files:
		raw, packed = sizes(files)
		rates.append((raw / image[name], packed / image[name], name, image[name]))
		print("%-10s budget %5d, %7d bytes, packed %7d: %4.0f and %4.0f a unit" % (name, image[name], raw, packed, *rates[-1][:2]))
hero = sizes(glob.glob(os.path.join(ROOT, "plrgfx/warrior/wls/*.cl2")))
objects = sizes(glob.glob(os.path.join(ROOT, "objects/*.cel")))
missiles = sizes(glob.glob(os.path.join(ROOT, "missiles/*.cl2")))
print("monsters of a full level: raw %.2f to %.2f MB, packed %.2f to %.2f MB" % tuple(BUDGET * f(r[i] for r in rates) / 1048576
	for i in (0, 1) for f in (min, max)))
for name, (raw, packed) in (("the hero, one weapon", hero), ("all the objects", objects), ("all the spells found", missiles)):
	print("%s: raw %.2f MB, packed %.2f MB" % (name, raw / 1048576, packed / 1048576))
