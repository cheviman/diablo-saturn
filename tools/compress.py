"""
	Name:         compress.py
	Description:  What the animations take compressed in pieces that can be taken out alone: the file, a direction, a frame.
	              Usage: py -3.14t compress.py <extracted folder>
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


def packed(data):
	return min(len(data), len(zlib.compress(data, 9)))


def one(path):
	data = art.read(path)
	groups = art.cl2_groups(data)
	return (len(data), packed(data), sum(packed(b"".join(g)) for g in groups), sum(packed(f) for g in groups for f in g),
		max(len(b"".join(g)) for g in groups))


def main():
	folders = sorted(d for d in glob.glob(os.path.join(sys.argv[1], "monsters", "*")) if os.path.isdir(d))
	folders += sorted(d for d in glob.glob(os.path.join(sys.argv[1], "plrgfx", "warrior", "*")) if os.path.isdir(d))
	totals = [0] * 4
	print("%-12s %8s %8s %8s %8s  largest direction" % ("", "raw", "file", "direct.", "frame"))
	with ThreadPoolExecutor(4) as pool:
		for folder in folders:
			files = sorted(glob.glob(os.path.join(folder, "*.cl2")))
			rows = list(pool.map(one, files))
			if not rows:
				continue
			sums = [sum(r[i] for r in rows) for i in range(4)]
			totals = [a + b for a, b in zip(totals, sums)]
			print("%-12s %8d %8d %8d %8d  %d" % (os.path.basename(folder), *sums, max(r[4] for r in rows)))
	print("%-12s %8d %8d %8d %8d" % ("all", *totals))
	print("of the raw: file %.0f %%, direction %.0f %%, frame %.0f %%" % tuple(100 * t / totals[0] for t in totals[1:]))


main()
