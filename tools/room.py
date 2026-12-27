"""
	Name:         room.py
	Description:  What a level's art takes of the cartridge, if only what it uses is loaded: py -3.14t tools/room.py <text of logic/pcstats.cpp's>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""
import os
import struct
import sys

ART = "data/disc/art/"


def animations(name):
	data = open(ART + name, "rb").read()
	count = struct.unpack_from(">I", data, 8)[0]
	records = [(data[20 + 16 * i:28 + 16 * i].rstrip(b"\0").decode(), struct.unpack_from(">I", data, 28 + 16 * i)[0]) for i in range(count)]
	starts = sorted({at for _, at in records if at} | {len(data)})
	return {n: (starts[starts.index(at) + 1] - at if at else 0) for n, at in records}, len(data)


til = open(ART + "L1.TIL", "rb").read()
magic, pieces, blocks, micros, places, start, high, specials = struct.unpack_from(">8I", til)
place = struct.unpack_from(">%dI" % (blocks + 2), til, places)
objects, _ = animations("OBJECTS.ART")
kinds = {}
for line in open(sys.argv[1]):
	words = line.split()
	level, what, rest = int(words[2]), words[3], words[4:]
	if level == 0:
		continue
	if what == "pieces":
		used = {struct.unpack_from(">H", til, micros + (int(p) * high * 2 + m) * 2)[0] & 0xFFF for p in rest if int(p) < pieces + specials for m in range(high * 2)}
		size = sum(place[b + 1] - place[b] for b in used if b)
	elif what == "objects":
		size = sum(objects.get(o, 0) for o in rest)
	else:
		size = sum(os.path.getsize(ART + k.split("\\")[0].upper() + ".ART") for k in rest if not k.startswith("golem"))
	kinds.setdefault((level, what), []).append(size)
print("L1.TIL: %d in blocks, %d before them; objects: %d" % (len(til) - start, start, sum(objects.values())))
for key, sizes in sorted(kinds.items()):
	print("level %d %-8s" % key, "games %d, least %d, most %d" % (len(sizes), min(sizes), max(sizes)))
for name in ("OBJECTS.ART", "MISSILE1.ART", "HERO_D.ART", "ZOMBIE.ART"):
	print(name, " ".join("%s:%d" % one for one in sorted(animations(name)[0].items(), key=lambda a: -a[1])))
