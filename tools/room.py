"""
	Name:         room.py
	Description:  What each level takes of the 4 MB cartridge, as the disc loads it (game/scene.cpp's logic_level_ready, game/view.c's
	              view_tiles_open, game/art.c's art_keep), from the text of tests/sweep/fit.cpp or logic/pcstats.cpp:
	                  py -3.14t tools/room.py <text>... [--room <bytes>] [--list <count>] [--seed <hex>]
	              --room is what low work RAM takes of the tiles' blocks (the disc's `left` less `other`, when `left` is more; 0 by itself,
	              which is the most that the cartridge can be asked for). --list prints so many of the fullest seeds. --seed shows one seed's
	              levels, step by step. Control: a disc built with PLAY_SAY says "the cartridge: N bytes" for its seed, and it has to be
	              the same here. Ends with 1 if some level doesn't fit.
	Version:      0.2.0
	Created:      26-12-2026
	Modified:     31-12-2026 (0.2.0: the whole cartridge and every check of the disc's, over many seeds)
	Author:       Sebastian Toyos
"""
import concurrent.futures
import os
import struct
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DISC = os.path.join(HERE, "data", "disc")
ART = os.path.join(DISC, "art")

CARTRIDGE = 0x400000		# logic/saturn.c: CART_SIZE
STORE = 0x18000				# its STORE_SIZE, the kept levels at the end
END = CARTRIDGE - STORE		# platform_room_end()
SECTOR = 2048
HERO_ROOM = 298 * SECTOR	# game/scene.cpp: HeroRoom
DOORS = range(391, 412)		# game/scene.cpp: DoorPieces to DoorPiecesEnd
BLOCK_NUMBER = 0xFFF		# game/view.c
AWAY = b"levels/towndata/"	# logic/assets.cpp: Away
TILES_KEPT_MOST = 0x65000	# game/scene.cpp: TilesKeptMost


def sectors(size):
	return (size + SECTOR - 1) // SECTOR * SECTOR


def file_size(name, folder=ART):
	return os.path.getsize(os.path.join(folder, name))


def trimmed(name):
	"""The data block as logic_data_trim (logic/assets.cpp) leaves it, the town's maps out."""
	with open(os.path.join(DISC, name), "rb") as file:
		data = file.read()
	size = len(data)
	for i in range(struct.unpack_from(">I", data)[0]):
		place, _, length = struct.unpack_from(">3I", data, 4 + 12 * i)
		if data[place:place + len(AWAY)] == AWAY:
			size -= length & ~15
	return size


class Tiles:
	"""A level's tiles file, as view.c's tiles_t."""
	def __init__(self, name):
		with open(os.path.join(ART, name), "rb") as file:
			data = file.read()
		self.size = len(data)
		magic, self.pieces, blocks, micros, places, start, self.high, self.specials = struct.unpack_from(">8I", data)
		place = struct.unpack_from(">%dI" % (blocks + 2), data, places)
		self.sizes = [place[i + 1] - place[i] for i in range(blocks + 1)]
		count = (self.pieces + self.specials) * self.high * 2
		self.micros = struct.unpack_from(">%dH" % count, data, micros)

	def used(self, pieces):
		width = self.high * 2
		return {self.micros[p * width + n] & BLOCK_NUMBER for p in pieces if p < self.pieces + self.specials for n in range(width)}

	def kept(self, pieces, blocks_room):
		"""The bytes of blocks that stay in the cartridge."""
		of_map = self.used(pieces)
		later = self.used(range(self.pieces, self.pieces + self.specials)) | self.used(DOORS)
		moved = 0
		for i in range(1, len(self.sizes)):
			if i in of_map and moved + self.sizes[i] <= blocks_room:
				moved += self.sizes[i]
		return sum(self.sizes[i] for i in (of_map | later) if i) - moved


class Animations:
	"""An art file's animations and the bytes of each."""
	def __init__(self, name):
		with open(os.path.join(ART, name), "rb") as file:
			data = file.read()
		head, count = struct.unpack_from(">2I", data, 4)
		records = [(data[20 + 16 * i:28 + 16 * i].rstrip(b"\0").decode(), struct.unpack_from(">I", data, 28 + 16 * i)[0]) for i in range(count)]
		starts = sorted({at for _, at in records if at} | {head})
		self.first = starts[0]
		self.sizes = {n: starts[starts.index(at) + 1] - at for n, at in records if at}
		self.total = len(data)

	def kept(self, wanted):
		"""art_keep's: the file up to the first animation, and the wanted ones one after the other."""
		return self.first + sum(size for name, size in self.sizes.items() if name in wanted)


class Disc:
	def __init__(self):
		self.base = sectors(sectors(trimmed("LOGIC2.BIN")) + file_size("UI.BIN", DISC))
		self.objects = Animations("OBJECTS.ART")
		self.tiles = {name: Tiles(name) for name in ("L1.TIL", "TOWN.TIL")}
		self.cache = {}
		self.planned = 0

	def level(self, level, pieces, objects, kinds, blocks_room=0, hero="HERO_N.ART", trace=None):
		"""The bytes from platform_data() once the level is in, the steps that didn't fit, and whether MISSILE2.ART did."""
		place = self.base
		failed = []

		def ask(name, size, step=None, needs_room=True):
			"""A file is read at `place` if its bytes and a sector's less one fit; `step` is what stays of it."""
			nonlocal place
			fits = place + size + SECTOR - 1 <= END
			if trace is not None:
				trace.append("%-12s %8d at %8d%s" % (name, size, place, "" if fits else "  DOES NOT FIT"))
			if not fits and needs_room:
				failed.append(name)
			place += sectors(size) if step is None else step

		town = level == 0
		for name in ("ITEMS.ART", "MISSILE1.ART"):
			ask(name, file_size(name))
		if town:
			for name in (hero.replace("HERO_", "TOWN_"), "TOWNERS.ART"):
				ask(name, file_size(name))
		else:
			ask(hero, file_size(hero), HERO_ROOM)
			# Read whole, then cut to the animations that are used.
			ask("OBJECTS.ART", self.objects.total, sectors(self.objects.kept(objects)))
		name = "TOWN.TIL" if town else "L1.TIL"
		files = {kind.split("\\")[0].upper() + ".ART" for kind in kinds}
		monsters = sum(sectors(file_size(one)) for one in files if os.path.exists(os.path.join(ART, one)))
		# scene.cpp's plan for a level whose monsters might not fit: so much more of the tiles to low work RAM. //? The disc also
		# keeps LeftLeast of what low work RAM has, which is only known there.
		over = place + TILES_KEPT_MOST + monsters + SECTOR - 1 - END
		if not town and over > 0:
			blocks_room = max(blocks_room, over + 4096)
			self.planned += 1
		key = name, pieces, blocks_room
		if key not in self.cache:
			self.cache[key] = self.tiles[name].kept([int(p) for p in pieces], blocks_room)
		ask(name, self.tiles[name].size, sectors(self.cache[key]))
		# view_start() reads it without asking for room, and the monsters go over it: past END are the kept levels.
		screen = "SCREEN%d.BIN" % (0 if town else (level - 1) % 5 + 1)
		ask(screen, sectors(file_size(screen)), 0)
		for kind in sorted(kinds):
			name = kind.split("\\")[0].upper() + ".ART"
			if os.path.exists(os.path.join(ART, name)):
				ask(name, file_size(name))
			else:
				failed.append(name + " is not on the disc")
		# scene.cpp leaves this one out when there is no room: the second file's missiles are then not drawn.
		others = file_size("MISSILE2.ART")
		missiles = place + others + SECTOR - 1 < END
		if missiles:
			ask("MISSILE2.ART", others)
		return place, failed, missiles


def levels_read(path):
	"""One (seed, level, its lines by their word) after the other: a seed's lines are together."""
	at, stats = None, {}
	with open(path) as file:
		for line in file:
			words = line.split()
			if not words or words[0] != "stat":
				continue
			if words[1] == "level":
				words.insert(1, "-")
			key = words[1], int(words[3])
			if key != at or words[4] in stats:
				if at is not None:
					yield at[0], at[1], stats
				at, stats = key, {}
			stats[words[4]] = tuple(words[5:])
	if at is not None:
		yield at[0], at[1], stats


def measure(job):
	"""A text's levels: by level, each seed's bytes, steps that didn't fit, MISSILE2.ART and kinds; and the most of each count."""
	path, room, one = job
	disc = Disc()
	results, most = {}, {}
	for seed, level, stats in levels_read(path):
		for what in ("counts", "kept"):
			for pair in stats.get(what, ()):
				name, value = pair.split("=")
				name = name if what == "counts" else "kept " + name
				if name not in most or int(value) > most[name][0]:
					most[name] = (int(value), seed, level)
		if "pieces" not in stats or (one and seed != one.lower()):
			continue
		trace = [] if one else None
		place, failed, missiles = disc.level(level, stats["pieces"], stats.get("objects", ()), stats.get("kinds", ()), room, trace=trace)
		results.setdefault(level, []).append((place, seed, failed[0] if failed else None, missiles, stats.get("kinds", ())))
		if one:
			print("seed %s level %d: the cartridge: %d bytes" % (seed, level, place))
			print("\n".join(trace))
	return results, most, disc.planned


def percentile(values, part):
	return values[min(len(values) - 1, int(len(values) * part))]


def main():
	arguments = sys.argv[1:]
	options = {"--room": "0", "--list": "5", "--seed": None}
	for name in options:
		if name in arguments:
			at = arguments.index(name)
			options[name] = arguments[at + 1]
			del arguments[at:at + 2]
	room, listed, one = int(options["--room"]), int(options["--list"]), options["--seed"]
	jobs = [(path, room, one) for path in arguments]
	# Each text in a process of its own: the sum is Python's, and threads wouldn't share it out (with the GIL).
	with concurrent.futures.ProcessPoolExecutor(min(len(jobs), 16)) as pool:
		parts = list(pool.map(measure, jobs))
	results, most, planned = {}, {}, 0
	for of_level, counts, sent in parts:
		planned += sent
		for level, rows in of_level.items():
			results.setdefault(level, []).extend(rows)
		for name, value in counts.items():
			if name not in most or value[0] > most[name][0]:
				most[name] = value
	print("room's end %d (the cartridge %d less %d of kept levels); blocks to low work RAM at most %d" % (END, CARTRIDGE, STORE, room))
	print("levels whose tiles went to low work RAM for the monsters' sake: %d" % planned)
	failures = 0
	for level in sorted(results):
		rows = sorted(results[level], key=lambda r: (-r[0], r[1]))
		sizes = [r[0] for r in rows][::-1]
		bad = [r for r in rows if r[2]]
		failures += len(bad)
		print("level %d: %d seeds; cartridge least %d, half %d, 9 in 10 %d, 99 in 100 %d, most %d (%d free); don't fit %d; without MISSILE2.ART %d" % (
		    level, len(sizes), sizes[0], percentile(sizes, 0.5), percentile(sizes, 0.9), percentile(sizes, 0.99), sizes[-1], END - sizes[-1], len(bad),
		    sum(1 for r in rows if not r[3])))
		for place, seed, _, _, kinds in rows[:listed]:
			print("  seed %s: %d, %s" % (seed, place, " ".join(kinds)))
		reasons = {}
		for r in bad:
			reasons.setdefault(r[2], []).append(r[1])
		for reason, seeds in reasons.items():
			print("  at %s: %d seeds, such as %s" % (reason, len(seeds), " ".join(sorted(seeds)[:5])))
	for name, (value, seed, level) in sorted(most.items()):
		print("most %-14s %7d (seed %s, level %d)" % (name, value, seed, level))
	return 1 if failures else 0


if __name__ == "__main__":
	sys.exit(main())
