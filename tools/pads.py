"""
	Name:         pads.py
	Description:  A game's seed and buttons, as the disc or the PC says them (`seed %x`, `pad <tick> <bits>`), to the PADS.BIN that the played
	              disc plays by itself: the seed, how many, and by each a tick and the buttons from it on. The last is the end.
	              Usage: py -3.14t -I pads.py <text> <ticks> <PADS.BIN>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import re
import struct
import sys

text = open(sys.argv[1], encoding="latin-1").read()
ticks = int(sys.argv[2])
seed = int(re.search(r"^seed ([0-9a-f]+)", text, re.M).group(1), 16)
pads = [(int(t), int(b, 16)) for t, b in re.findall(r"^pad (\d+) ([0-9a-f]+)", text, re.M)]
pads = [(0, 0)] + [p for p in pads if p[0] < ticks] + [(ticks, 0)]
open(sys.argv[3], "wb").write(struct.pack(">II", seed, len(pads)) + b"".join(struct.pack(">II", *p) for p in pads))
print("%d changes, %d ticks" % (len(pads) - 2, ticks))
