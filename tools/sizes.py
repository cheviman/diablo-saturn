"""
	Name:         sizes.py
	Description:  What the shareware's art takes: each animation as the PC keeps it (CL2) and cut to its opaque box at
	              8 and at 4 bits a dot, and the level's blocks. Usage: py -3.14t sizes.py <extracted folder>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import glob
import os
import sys
import zlib
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art

ROOT = sys.argv[1]
SOURCE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../upstream/devilutionx/assets/txtdata/monsters/monstdat.tsv")
ACTIONS = {"n": "stand", "w": "walk", "a": "attack", "h": "hit", "d": "death", "s": "special"}
# The hero's frame widths, player.cpp's GetPlayerSpriteWidth for the warrior: 96, but 128 for these actions.
HERO_WIDE = ("at", "bl", "dt")


def measure(path, width):
	data = art.read(path)
	groups = art.cl2_groups(data)
	dots, rows, largest, colours = 0, 0, 0, []
	for group in groups:
		for frame in group:
			picture = art.cl2_decode(frame, width)
			_, _, w, h = art.bounds(picture)
			w = (w + 7) & ~7
			dots += w * h
			rows += h
			largest = max(largest, w * h)
			colours.append(len({d for row in picture for d in row if d is not None}))
	return {"file": len(data), "frames": len(groups[0]), "groups": len(groups), "dots": dots, "largest": largest,
		"zlib": len(zlib.compress(data, 9)), "colours": max(colours), "mean_colours": sum(colours) / len(colours)}


def table(title, jobs):
	print("\n" + title)
	print("%-26s %6s %7s %8s %8s %8s %7s" % ("animation", "frames", "file", "boxes8", "zlib", "largest", "colours"))
	with ThreadPoolExecutor(12) as pool:
		results = list(pool.map(lambda job: measure(job[1], job[2]), jobs))
	total = {"file": 0, "dots": 0, "zlib": 0}
	for (name, _, _), r in zip(jobs, results):
		print("%-26s %2dx%-3d %7d %8d %8d %8d %3d/%3.0f" % (name, r["groups"], r["frames"], r["file"], r["dots"], r["zlib"],
			r["largest"], r["colours"], r["mean_colours"]))
		for key in total:
			total[key] += r[key]
	print("%-26s %6s %7d %8d %8d" % ("total", "", total["file"], total["dots"], total["zlib"]))
	return total, results


def main():
	lines = [line.split("\t") for line in open(SOURCE, encoding="utf8").read().splitlines()]
	head = lines[0]
	suffix, width, image = head.index("assetsSuffix"), head.index("width"), head.index("image")
	kinds = {}
	for line in lines[1:]:
		kinds.setdefault(line[suffix], (int(line[width]), int(line[image])))
	compared = []
	for name, (dots, value) in kinds.items():
		stem = os.path.join(ROOT, "monsters", *name.split("\\"))
		jobs = [("%s %s" % (name.split("\\")[-1], ACTIONS[c]), stem + c + ".cl2", dots) for c in "nwahds" if os.path.exists(stem + c + ".cl2")]
		if jobs:
			total, _ = table("%s (width %d, the game's budget value %d)" % (name, dots, value), jobs)
			compared.append((name, value, total["file"]))
	print("\nthe game's budget value against the files' bytes")
	for name, value, size in compared:
		print("%-22s %5d %8d  %.0f bytes a unit" % (name, value, size, size / value))
	for folder in ("wln", "wlb", "wld", "wlh"):
		jobs = [(os.path.basename(p), p, 128 if os.path.basename(p)[3:5] in HERO_WIDE else 96)
			for p in sorted(glob.glob(os.path.join(ROOT, "plrgfx/warrior", folder, "*.cl2")))]
		if jobs:
			table("the hero, %s" % folder, jobs)
	for folder, name, blocks in (("levels/l1data", "l1", 10), ("levels/towndata", "town", 16)):
		tiles = art.Tileset(os.path.join(ROOT, folder), name, blocks)
		kinds = [0] * 6
		used = {v for piece in tiles.pieces for v in piece if v}
		for value in used:
			kinds[(value & 0x7000) >> 12] += 1
		print("\n%s: %d blocks, %d pieces, %d megatiles; used by type %s; CEL %d bytes, zlib %d" % (name, tiles.count,
			len(tiles.pieces), len(tiles.megatiles), kinds, len(tiles.cel), len(zlib.compress(tiles.cel, 9))))


main()
