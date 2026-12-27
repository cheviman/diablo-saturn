"""
	Name:         packart.py
	Description:  Makes the game disc's art files from the shareware's art: one .ART a monster folder, a missile
	              graphic and a hero's look (dungeon and town), HERO.ART, OBJECTS.ART, ITEMS.ART, TOWNERS.ART (each
	              frame's opaque box as runs, Huffman coded), L1.TIL and TOWN.TIL (the tiles, the arches and trees
	              with them), SCREEN.BIN and SCREEN0..5.BIN (the palettes, the lights, the panel). Every .ART and .TIL
	              is decoded back from its own bytes and compared with the originals. The layout is
	              notes/art-format.md's.
	              Usage: py -3.14t -I packart.py <extracted folder> <DevilutionX folder> <out folder>
	Version:      0.2.0
	Created:      26-12-2026
	Modified:     26-12-2026
	Author:       Sebastian Toyos

	All files are big-endian, as the SH-2 reads them.
"""

import csv
import glob
import os
import struct
import sys
import time
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import art

if len(sys.argv) != 4:
	sys.exit("usage: packart.py <extracted folder> <DevilutionX folder> <out folder>")
ROOT, UPSTREAM, OUT = sys.argv[1], sys.argv[2], sys.argv[3]

THREADS = 10
MAGIC_ART, MAGIC_TIL, MAGIC_SCREEN = 0x44415254, 0x44544C31, 0x44534352
CODE_LIMIT = 10
END = 0
CLEAR_MAX = 127
LITERAL_BASE, LITERAL_MAX = 127, 64
FILL_BASE, FILL_MAX = 190, 65
# From this many equal dots a fill costs fewer bits than the literals.
FILL_FROM = 3
CEL_HEADER = 10
LEVELS = 8
# Blocks a piece in the .min file: l1's and the town's (SetDungeonMicros).
PIECE_BLOCKS = 10
TOWN_BLOCKS = 16
SPECIAL_WIDTH = 64
BLOCK = 32
ITEM_WIDTH = 96
# CowSprites (towners.cpp) loads it with this width; towners.tsv gives cows no path.
COW_WIDTH = 128
# priest8.cel is in no row of towners.tsv and in no code; the other towners' width.
PRIEST_WIDTH = 96
# A CL2 frame's header has the place of every 32nd row from the bottom: what the width is checked against.
CL2_HEADER_ROWS = 32
PANEL_WIDTH, PANEL_HEIGHT = 640, 128
MONSTER_ANIMATIONS = ("n", "w", "a", "h", "d", "s")
HERO_ANIMATIONS = (("as", "wld", 96), ("aw", "wld", 96), ("at", "wld", 128), ("ht", "wld", 96), ("bl", "wld", 96),
	("lm", "wld", 96), ("st", "wld", 96), ("wl", "wld", 96), ("dt", "wln", 128))
# The second letter of a look's folder, wl<look>: what the hero holds.
HERO_LOOKS = "nusdbamht"
# sprites.tsv's names for the animations' files. The bow's attack has its own width (GetPlayerSpriteWidth).
# The fire's and the magic's (fm, qm) are 0.5 MB a look that the cartridge has no room for: a warrior casts all with the lightning's.
LOOK_ANIMATIONS = (("as", "stand"), ("aw", "walk"), ("at", "attack"), ("ht", "swHit"), ("lm", "lightning"), ("bl", "block"),
	("dt", "death"))
# What the first four levels' monsters and traps and a warrior's first spells show: always in the cartridge. The rest goes in when it fits.
MISSILES_COMMON = ("arrows", "fireba", "miniltng", "lghning", "bluexbk", "bluexfr", "bigexp", "magblos", "holy", "holyexpl", "inferno",
	"firewal", "portal", "larrow", "farrow", "shatter1", "manashld", "thinlght")
TOWN_ANIMATIONS = (("st", "stand"), ("wl", "walk"))
# items.cpp's ItemDropNames.
ITEM_DROP_NAMES = ("armor2", "axe", "fbttle", "bow", "goldflip", "helmut", "mace", "shield", "swrdflip", "rock", "cleaver",
	"staff", "ring", "crownf", "larmor", "wshield", "scroll", "fplatear", "fbook", "food", "fbttlebb", "fbttledy",
	"fbttleor", "fbttlebr", "fbttlebl", "fbttleby", "fbttlewh", "fbttledb", "fear", "fbrain", "fmush", "innsign", "bldstn",
	"fanvil", "flazstaf", "bombs1", "halfps1", "wholeps1", "runes1", "teddys1", "cows1", "donkys1", "mooses1")


def align(data, to=4):
	return data + bytes(-len(data) % to)


# The originals.

def table(path):
	with open(os.path.join(UPSTREAM, "assets/txtdata", path), newline="", encoding="utf-8") as file:
		return list(csv.DictReader(file, delimiter="\t"))


def widths_by(rows, key, column):
	"""One width a name; rows with 0 give none."""
	found = {}
	for row in rows:
		if int(row[column] or 0):
			found.setdefault(key(row), set()).add(int(row[column]))
	return {name: widths.pop() if len(widths) == 1 else None for name, widths in found.items()}


def cel_frames(data):
	"""A one-direction CEL's frames, each without its optional header."""
	count = struct.unpack_from("<I", data)[0]
	if struct.unpack_from("<I", data, count * 4 + 4)[0] != len(data):
		raise ValueError("a CEL with several groups")
	offsets = struct.unpack_from("<%dI" % (count + 1), data, 4)
	frames = []
	for i in range(count):
		frame = data[offsets[i]:offsets[i + 1]]
		if struct.unpack_from("<H", frame)[0] == CEL_HEADER:
			frame = frame[CEL_HEADER:]
		frames.append(frame)
	return frames


def cel_decode(frame, width):
	"""A CEL frame as rows from the top; the file has them from the bottom."""
	rows, at = [], 0
	while at < len(frame):
		row = []
		while len(row) < width:
			run = frame[at]
			at += 1
			if run >= 0x80:
				row += [None] * (256 - run)
			else:
				row += frame[at:at + run]
				at += run
		if len(row) != width:
			raise ValueError("a CEL run passes the row's end")
		rows.append(row)
	return rows[::-1]


def box(rows, frame_width):
	"""x, bottom, w, h and the top row, as pack.py's main() boxes a frame."""
	x, y, w, h = art.bounds(rows)
	if not w:
		x, y, w, h = 0, 0, 8, 1
	w = (w + 7) & ~7
	x = min(x, frame_width - w)
	bottom = len(rows) - y - h
	if not (0 <= x <= 255 and 0 <= bottom <= 255 and w <= 255 and h <= 255):
		raise ValueError("a box past a byte: %d %d %d %d" % (x, bottom, w, h))
	return x, bottom, w, h, y


# The packing.

def symbols(dots):
	"""A box's line of dots as (is_run_code, symbol) pairs, the end included."""
	out, literal = [], []

	def flush():
		for i in range(0, len(literal), LITERAL_MAX):
			part = literal[i:i + LITERAL_MAX]
			out.append((True, LITERAL_BASE + len(part)))
			out.extend((False, d) for d in part)
		literal.clear()

	end = len(dots)
	while end and dots[end - 1] is None:
		end -= 1
	at = 0
	while at < end:
		dot, to = dots[at], at + 1
		while to < end and dots[to] == dot:
			to += 1
		count = to - at
		if dot is None:
			flush()
			while count:
				part = min(count, CLEAR_MAX)
				out.append((True, part))
				count -= part
		elif count >= FILL_FROM:
			flush()
			while count >= 2:
				part = min(count, FILL_MAX)
				out.append((True, FILL_BASE + part))
				out.append((False, dot))
				count -= part
			literal.extend([dot] * count)
		else:
			literal.extend([dot] * count)
		at = to
	flush()
	out.append((True, END))
	return out


def code_lengths(counts):
	"""Huffman lengths of CODE_LIMIT bits at most, by package-merge."""
	lengths = bytearray(256)
	leaves = sorted((n, (s,)) for s, n in enumerate(counts) if n)
	if len(leaves) == 1:
		lengths[leaves[0][1][0]] = 1
	if len(leaves) < 2:
		return bytes(lengths)
	level = leaves
	for _ in range(CODE_LIMIT - 1):
		pairs = [(level[i][0] + level[i + 1][0], level[i][1] + level[i + 1][1]) for i in range(0, len(level) - 1, 2)]
		level = sorted(leaves + pairs, key=lambda item: item[0])
	for _, members in level[:2 * len(leaves) - 2]:
		for s in members:
			lengths[s] += 1
	return bytes(lengths)


def codes(lengths):
	"""Canonical codes, as RFC 1951 3.2.2."""
	count = [0] * (CODE_LIMIT + 1)
	for n in lengths:
		if n:
			count[n] += 1
	next_code, code = [0] * (CODE_LIMIT + 1), 0
	for n in range(1, CODE_LIMIT + 1):
		code = (code + count[n - 1]) << 1
		next_code[n] = code
	out = [None] * 256
	for s, n in enumerate(lengths):
		if n:
			out[s] = (next_code[n], n)
			next_code[n] += 1
	return out


def frame_bits(stream, dot_codes, run_codes):
	out, held, bits = bytearray(), 0, 0
	for is_run, s in stream:
		code, n = (run_codes if is_run else dot_codes)[s]
		held = held << n | code
		bits += n
		while bits >= 16:
			bits -= 16
			out += struct.pack(">H", held >> bits)
			held &= (1 << bits) - 1
	if bits:
		out += struct.pack(">H", held << (16 - bits))
	out += bytes(2)
	return bytes(out)


def build(animations):
	"""The file from (name, width, directions) triples; directions is a list of lists of rows, or None."""
	dot_counts, run_counts = [0] * 256, [0] * 256
	packed, frames, largest, most = [], 0, (0, 0), 0
	for name, width, directions in animations:
		if directions is None:
			packed.append(None)
			continue
		per = len(directions[0])
		if len(name) > 8 or any(len(d) != per for d in directions):
			raise ValueError("%s: %s frames a direction" % (name, [len(d) for d in directions]))
		records, seen = [], {}
		for direction in directions:
			for rows in direction:
				# The same list again is a direction padded with its last frame: its record is repeated.
				if id(rows) in seen:
					records.append(records[seen[id(rows)]])
					continue
				seen[id(rows)] = len(records)
				x, bottom, w, h, y = box(rows, width)
				stream = symbols([d for row in rows[y:y + h] for d in row[x:x + w]])
				for is_run, s in stream:
					(run_counts if is_run else dot_counts)[s] += 1
				records.append((x, bottom, w, h, stream))
				frames += 1
				largest = max(largest, (w, h), key=lambda b: b[0] * b[1])
				most = max(most, len(stream))
		packed.append((width, per, len(directions), records))

	dot_lengths, run_lengths = code_lengths(dot_counts), code_lengths(run_counts)
	dot_codes, run_codes = codes(dot_lengths), codes(run_lengths)
	at_dots = 20 + 16 * len(animations)
	at_runs = at_dots + 256
	at = at_runs + 256
	entries, bodies = b"", b""
	for (name, _, _), one in zip(animations, packed):
		entries += struct.pack(">8sII", name.encode("ascii"), at if one else 0, 0)
		if not one:
			continue
		width, per, count, records = one
		start = at + 8 + 8 * len(records)
		head, bits = struct.pack(">4H", width, per, count, 0), bytearray()
		placed = {}
		for record in records:
			x, bottom, w, h, stream = record
			if id(record) not in placed:
				placed[id(record)] = start + len(bits)
				bits += frame_bits(stream, dot_codes, run_codes)
			head += struct.pack(">IBBBB", placed[id(record)], x, bottom, w, h)
		body = align(head + bits)
		bodies += body
		at += len(body)
	header = struct.pack(">5I", MAGIC_ART, at, len(animations), at_dots, at_runs)
	return header + entries + dot_lengths + run_lengths + bodies, frames, largest, most


# The check: it reads only the file's bytes, and shares nothing with the packing above.

def lookup(lengths):
	"""Indexed by the next 10 bits: (symbol, length)."""
	found, code = [None] * 1024, 0
	for size in range(1, 11):
		code <<= 1
		for symbol in range(256):
			if lengths[symbol] == size:
				first = code << (10 - size)
				if first + (1 << (10 - size)) > 1024:
					raise ValueError("the code lengths overflow")
				found[first:first + (1 << (10 - size))] = [(symbol, size)] * (1 << (10 - size))
				code += 1
	if any(n > 10 for n in lengths):
		raise ValueError("a code longer than 10 bits")
	return found


def decode_frame(data, start, total, dot_table, run_table):
	at, held, bits, used = start, 0, 0, 0

	def take(codes_table):
		nonlocal at, held, bits, used
		while bits < 10:
			# Past the file's end the peek sees zeros; the length check below rejects a code that needs them.
			word = data[at] << 8 | data[at + 1] if at < len(data) else 0
			held = (held << 16 | word) & 0xFFFFFFFF
			bits += 16
			at += 2
		entry = codes_table[held >> (bits - 10) & 1023]
		if entry is None:
			raise ValueError("a code that isn't one")
		bits -= entry[1]
		used += entry[1]
		return entry[0]

	dots = []
	while True:
		run = take(run_table)
		if run == 0:
			break
		if run <= 127:
			dots += [None] * run
		elif run <= 191:
			for _ in range(run - 127):
				dots.append(take(dot_table))
		else:
			dots += [take(dot_table)] * (run - 190)
		if len(dots) > total:
			raise ValueError("more dots than the box has")
	end = start + (used + 15) // 16 * 2
	if end + 2 > len(data) or data[end] or data[end + 1]:
		raise ValueError("no zero word after the frame")
	if used % 16 and struct.unpack_from(">H", data, end - 2)[0] & ((1 << (16 - used % 16)) - 1):
		raise ValueError("the last word isn't filled with zeros")
	return dots + [None] * (total - len(dots))


def check(file_name, data, animations):
	def fail(what):
		raise SystemExit("CHECK FAILED %s %s" % (file_name, what))

	magic, size, count, at_dots, at_runs = struct.unpack_from(">5I", data)
	if magic != 0x44415254 or size != len(data) or size % 4 or count != len(animations) or at_dots % 4 or at_runs % 4:
		fail("header")
	dot_table, run_table = lookup(data[at_dots:at_dots + 256]), lookup(data[at_runs:at_runs + 256])
	for i, (name, width, directions) in enumerate(animations):
		stored, at, zero = struct.unpack_from(">8sII", data, 20 + 16 * i)
		if stored.rstrip(b"\0").decode("ascii") != name or zero or bool(at) != (directions is not None) or at % 4:
			fail("animation %s: record" % name)
		if directions is None:
			continue
		got = struct.unpack_from(">4H", data, at)
		if got != (width, len(directions[0]), len(directions), 0):
			fail("animation %s: head %s" % (name, got))
		record = at + 8
		for d, direction in enumerate(directions):
			for f, rows in enumerate(direction):
				where = "animation %s direction %d frame %d" % (name, d, f)
				start, x, bottom, w, h = struct.unpack_from(">IBBBB", data, record)
				record += 8
				if (x, bottom, w, h) != box(rows, width)[:4] or start % 2:
					fail(where + ": box")
				try:
					dots = decode_frame(data, start, w * h, dot_table, run_table)
				except ValueError as error:
					fail("%s: %s" % (where, error))
				top = len(rows) - bottom - h
				if dots != [dot for row in rows[top:top + h] for dot in row[x:x + w]]:
					fail(where + ": dots")
				# The box put back in an empty frame has to give the whole original.
				whole = [[None] * width for _ in rows]
				for row in range(h):
					whole[top + row][x:x + w] = dots[row * w:(row + 1) * w]
				if whole != rows:
					fail(where + ": dots outside the box")


# The files.

def cel_groups(data):
	"""A CEL sheet's groups, as LoadCelSheet reads it: 8 places, then a CEL at each."""
	starts = struct.unpack_from("<8I", data)
	if starts[0] != 32:
		raise ValueError("not a CEL sheet")
	return [cel_frames(data[start:end]) for start, end in zip(starts, starts[1:] + (len(data),))]


# The files whose frame headers don't agree with the width; only added to, and read when the threads are done.
odd_rows = set()


def cl2_checked(frame, width, where):
	"""cl2_decode, and the width checked: the frame's header says where each 32nd row starts, which only the right width meets.
	A file that doesn't is told at the end, not stopped on: wlb/wlbat.cl2's header is for 128, and its picture is 96 wide
	(looked at), as sprites.tsv has it."""
	header = struct.unpack_from("<H", frame)[0]
	marks = struct.unpack_from("<%dH" % (header // 2), frame)[1:]
	at, dots, met = header, 0, {}
	while at < len(frame):
		met[at] = dots
		run = frame[at]
		at += 1
		if run < 0x80:
			dots += run
		elif 256 - run > art.FILL_LIMIT:
			dots += 256 - run - art.FILL_LIMIT
			at += 1
		else:
			dots += 256 - run
			at += 256 - run
	for i, mark in enumerate(marks):
		if mark and met.get(mark) != (i + 1) * CL2_HEADER_ROWS * width:
			odd_rows.add((where, width))
	if dots % width:
		raise SystemExit("%s: %d dots, not rows of %d" % (where, dots, width))
	return art.cl2_decode(frame, width)


def pack_art(job):
	name, sources = job
	animations, raw = [], 0
	for animation, path, width, kind in sources:
		if path is None:
			animations.append((animation, 0, None))
			continue
		paths = path if kind == "cl2s" else [path]
		datas = [art.read(p) for p in paths]
		raw += sum(len(data) for data in datas)
		if kind == "cl2":
			directions = [[cl2_checked(frame, width, path) for frame in group] for group in art.cl2_groups(datas[0])]
		elif kind == "cl2s":
			# A file a direction, each of one group; the shorter ones repeat their last frame.
			directions = []
			for one, data in zip(paths, datas):
				groups = art.cl2_groups(data)
				if len(groups) != 1:
					raise SystemExit("%s: %d groups in one direction's file" % (one, len(groups)))
				directions.append([cl2_checked(frame, width, one) for frame in groups[0]])
			per = max(len(d) for d in directions)
			for i, direction in enumerate(directions):
				if len(direction) < per:
					print("%s: direction %d has %d frames, padded to %d" % (name, i, len(direction), per))
					direction += [direction[-1]] * (per - len(direction))
		elif kind == "celsheet":
			directions = [[cel_decode(frame, width) for frame in group] for group in cel_groups(datas[0])]
		else:
			directions = [[cel_decode(frame, width) for frame in cel_frames(datas[0])]]
		animations.append((animation, width, directions))
	data, frames, largest, most = build(animations)
	path = os.path.join(OUT, name)
	with open(path, "wb") as file:
		file.write(data)
	data = art.read(path)
	check(name, data, animations)
	return name, raw, len(data), frames, largest, most


def missile_jobs():
	"""missile_sprites.tsv's graphics, an animation each: a file a direction, <name>.cl2 alone or <name>1.cl2 to <name>N.cl2."""
	found, out, used = {}, [("MISSILE1.ART", []), ("MISSILE2.ART", [])], set()
	for row in table("missiles/missile_sprites.tsv"):
		if row["name"]:
			one = (int(row["width"]), int(row["numFrames"]))
			if found.setdefault(row["name"], one) != one:
				sys.exit("missile %s: two rows that disagree" % row["name"])
	folder = os.path.join(ROOT, "missiles")
	for name, (width, count) in found.items():
		files = [name] if count == 1 else ["%s%d" % (name, i + 1) for i in range(count)]
		paths = [os.path.join(folder, f + ".cl2") for f in files]
		there = [os.path.isfile(p) for p in paths]
		if not any(there):
			continue
		if not all(there) or len(name) > 8:
			sys.exit("missile %s: files missing, or a name past 8 letters" % name)
		used.update(f.lower() + ".cl2" for f in files)
		out[0 if name in MISSILES_COMMON else 1][1].append((name, paths, width, "cl2s"))
	for path in sorted(glob.glob(os.path.join(folder, "*"))):
		if os.path.basename(path).lower() not in used:
			print("missiles/%s: in no row of missile_sprites.tsv, skipped" % os.path.basename(path))
	return out


def hero_jobs():
	with open(os.path.join(UPSTREAM, "assets/txtdata/classes/warrior/sprites.tsv"), newline="", encoding="utf-8") as file:
		widths = {row["Variable"]: row["Value"] for row in csv.DictReader(file, delimiter="\t")}

	def one(look, animation, column):
		# Only wln has the death, whatever is held (LoadPlrGFX does the same).
		kit = "wln" if animation == "dt" else "wl" + look
		path = os.path.join(ROOT, "plrgfx/warrior", kit, kit + animation + ".cl2")
		if look == "b" and animation == "at":
			column = "bow"
		return animation, path if os.path.isfile(path) else None, int(widths[column]), "cl2"

	out = []
	for look in HERO_LOOKS:
		for prefix, animations in (("HERO_", LOOK_ANIMATIONS), ("TOWN_", TOWN_ANIMATIONS)):
			sources = [one(look, animation, column) for animation, column in animations]
			missing = [a for a, path, _, _ in sources if path is None]
			if any(a != "bl" for a in missing):
				sys.exit("wl%s: no %s" % (look, missing))
			out.append((prefix + look.upper() + ".ART", sources))
	return out


def item_job():
	sources = []
	for name in ITEM_DROP_NAMES:
		path = os.path.join(ROOT, "items", name + ".cel")
		if os.path.isfile(path):
			sources.append((name, path, ITEM_WIDTH, "cel"))
	for path in sorted(glob.glob(os.path.join(ROOT, "items", "*.cel"))):
		if os.path.basename(path)[:-4] not in ITEM_DROP_NAMES:
			print("items/%s: not in ItemDropNames, skipped" % os.path.basename(path))
	return "ITEMS.ART", sources


def towner_job():
	widths = widths_by(table("towners/towners.tsv"), lambda r: r["animPath"].split("\\")[-1], "animWidth")
	sources = []
	for path in sorted(glob.glob(os.path.join(ROOT, "towners", "*", "*.cel"))):
		name = os.path.basename(path)[:-4]
		if name == "cow":
			sources.append((name, path, COW_WIDTH, "celsheet"))
			continue
		width = widths.get(name) or (PRIEST_WIDTH if name == "priest8" else None)
		if not width:
			sys.exit("towners/%s: no single width" % name)
		sources.append((name, path, width, "cel"))
	return "TOWNERS.ART", sources


def jobs():
	monsters = widths_by(table("monsters/monstdat.tsv"), lambda r: r["assetsSuffix"].split("\\")[0], "width")
	specials = {r["assetsSuffix"].split("\\")[0].lower() for r in table("monsters/monstdat.tsv") if r["hasSpecial"].lower() == "true"}
	out = []
	for folder in sorted(glob.glob(os.path.join(ROOT, "monsters", "*"))):
		if not os.path.isdir(folder):
			continue
		name = os.path.basename(folder)
		if len(name) > 8 or not monsters.get(name):
			sys.exit("monsters/%s: no single width, or a name past 8 letters" % name)
		by_letter = {}
		for path in sorted(glob.glob(os.path.join(folder, "*.cl2"))):
			letter = os.path.basename(path)[-5]
			if letter in by_letter or letter not in MONSTER_ANIMATIONS:
				sys.exit("%s: unexpected animation file" % path)
			by_letter[letter] = path
		# The zombie's special one is in the files and no monster asks for it (monstdat.tsv's hasSpecial).
		if name not in specials:
			by_letter.pop("s", None)
		out.append((name.upper() + ".ART", [(a, by_letter.get(a), monsters[name], "cl2") for a in MONSTER_ANIMATIONS]))

	out.append(("HERO.ART", [(a, os.path.join(ROOT, "plrgfx/warrior", kit, kit + a + ".cl2"), width, "cl2")
		for a, kit, width in HERO_ANIMATIONS]))

	objects = widths_by(table("objects/objdat.tsv"), lambda r: r["file"], "animWidth")
	sources = []
	for path in sorted(glob.glob(os.path.join(ROOT, "objects", "*.cel"))):
		name = os.path.basename(path)[:-4]
		if name not in objects:
			print("objects/%s.cel: in no row of objdat.tsv, skipped" % name)
			continue
		if len(name) > 8 or not objects[name]:
			sys.exit("objects/%s: no single width, or a name past 8 letters" % name)
		sources.append((name, path, objects[name], "cel"))
	out.append(("OBJECTS.ART", sources))
	out += [item_job(), towner_job()] + hero_jobs() + missile_jobs()
	names = [name for name, _ in out]
	if len(set(names)) != len(names):
		sys.exit("two files of one name: %s" % sorted(n for n in set(names) if names.count(n) > 1))
	return out


def rgb555(colour):
	r, g, b = (c >> 3 for c in colour)
	return 0x8000 | b << 10 | g << 5 | r


def block_bytes(kind, data):
	"""A block without the triangles' padding; the runs as they are."""
	if kind in (2, 3):
		rows, _ = art.triangle_rows(data, kind == 2, 31)
		return bytes(d for row in rows for d in row if d is not None)
	if kind in (4, 5):
		rows, at = art.triangle_rows(data, kind == 4, 16)
		return bytes(d for row in rows for d in row if d is not None) + data[at:at + 512]
	return data


def special_rows(path, high):
	"""The special frames, 64 wide, each padded at the top to a piece's height: their bottom is the tile's."""
	out = []
	for frame in cel_frames(art.read(path)):
		rows = cel_decode(frame, SPECIAL_WIDTH)
		if len(rows) > high * BLOCK:
			raise SystemExit("%s: a frame %d high, past a piece's %d" % (path, len(rows), high * BLOCK))
		out.append([[None] * SPECIAL_WIDTH for _ in range(high * BLOCK - len(rows))] + rows)
	return out


def run_bytes(rows):
	"""32 rows from the top as a block of kind 1: the bottom row first, no run past a row's end."""
	out = bytearray()
	for row in reversed(rows):
		at = 0
		while at < BLOCK:
			to = at + 1
			while to < BLOCK and (row[to] is None) == (row[at] is None):
				to += 1
			if row[at] is None:
				out.append(256 - (to - at))
			else:
				out.append(to - at)
				out += bytes(row[at:to])
			at = to
	return bytes(out)


def block_rows(kind, data):
	"""A .TIL block as 32 rows from the top, read as game/view.c's _block_draw reads it. The check's own."""
	rows, at = [], 0
	for i in range(BLOCK):
		if kind == 1:
			row = []
			while len(row) < BLOCK:
				run = data[at]
				at += 1
				if run >= 0x80:
					row += [None] * (256 - run)
				else:
					row += data[at:at + run]
					at += run
		else:
			if kind == 0 or (kind >= 4 and i >= 16):
				width = BLOCK
			else:
				width = 2 * (i + 1) if i < 16 else max(2 * (31 - i), 0)
			dots = list(data[at:at + width])
			at += width
			blank = [None] * (BLOCK - width)
			# Kinds 2 and 4 lean on the right side of their box.
			row = blank + dots if kind in (2, 4) else dots + blank
		if len(row) != BLOCK:
			raise ValueError("a row of %d dots" % len(row))
		rows.append(row)
	if at > len(data) or len(data) - at >= 4:
		raise ValueError("a block of %d bytes read to %d" % (len(data), at))
	return rows[::-1]


def check_tiles(file_name, data, tiles, specials):
	def fail(what):
		raise SystemExit("CHECK FAILED %s %s" % (file_name, what))

	magic, pieces, count, at_pieces, at_places, at_blocks, high, extra = struct.unpack_from(">8I", data)
	if (magic, pieces, high, extra, at_pieces) != (MAGIC_TIL, len(tiles.pieces), tiles.blocks // 2, len(specials), 32):
		fail("header")
	places = struct.unpack_from(">%dI" % (count + 2), data, at_places)
	if at_places % 4 or at_blocks != at_places + 4 * (count + 2) or at_blocks + places[-1] != len(data):
		fail("places")
	blocks, used = [None], set()
	for n in range(1, count + 1):
		if places[n] % 4 or places[n + 1] < places[n]:
			fail("block %d: place" % n)
		blocks.append(data[at_blocks + places[n]:at_blocks + places[n + 1]])
	empty = [[None] * BLOCK for _ in range(BLOCK)]
	decoded = {}

	def rows_of(value):
		if not value:
			return empty
		if value not in decoded:
			number = value & 0xFFF
			if not 1 <= number <= count:
				fail("block number %d" % number)
			used.add(number)
			decoded[value] = block_rows(value >> 12, blocks[number])
		return decoded[value]

	micros = struct.unpack_from(">%dH" % ((pieces + extra) * high * 2), data, at_pieces)
	for p, piece in enumerate(tiles.pieces):
		for n, value in enumerate(piece):
			mine = micros[p * high * 2 + n]
			if bool(mine) != bool(value) or (value and (mine >> 12 != (value & 0x7000) >> 12 or rows_of(mine) != tiles.block(value))):
				fail("piece %d block %d" % (p, n))
	for s, rows in enumerate(specials):
		whole = []
		for pair in range(high - 1, -1, -1):
			at = (pieces + s) * high * 2 + pair * 2
			whole += [left + right for left, right in zip(rows_of(micros[at]), rows_of(micros[at + 1]))]
		if whole != rows:
			fail("special %d" % s)
	if len(used) != count:
		fail("%d blocks of %d used" % (len(used), count))
	return "%d pieces and %d specials rebuilt" % (pieces, extra)


def pack_tiles(job):
	file_name, tiles, special_path = job
	high = tiles.blocks // 2
	specials = special_rows(special_path, high)
	blocks, index, offsets, of_value = bytearray(), {}, [], {}

	def number(kind, data):
		# Equal blocks are one, wherever they come from.
		if (kind, data) not in index:
			offsets.append(len(blocks))
			index[kind, data] = len(offsets) | kind << 12
			blocks.extend(align(data))
		return index[kind, data]

	def ordinary(value):
		if not value:
			return 0
		if value not in of_value:
			frame, kind = value & 0xFFF, (value & 0x7000) >> 12
			of_value[value] = number(kind, block_bytes(kind, tiles.cel[tiles.offsets[frame - 1]:tiles.offsets[frame]]))
		return of_value[value]

	micros = [ordinary(v) for piece in tiles.pieces for v in piece]
	for rows in specials:
		for pair in range(high):
			top = (high - 1 - pair) * BLOCK
			for x in (0, BLOCK):
				part = [row[x:x + BLOCK] for row in rows[top:top + BLOCK]]
				solid = any(dot is not None for row in part for dot in row)
				micros.append(number(1, run_bytes(part)) if solid else 0)
	if len(offsets) > 0xFFF:
		return "%s NOT WRITTEN: %d blocks, more than 12 bits number" % (file_name, len(offsets))
	micros = align(struct.pack(">%dH" % len(micros), *micros))
	places = struct.pack(">%dI" % (len(offsets) + 2), 0, *offsets, len(blocks))
	at_pieces = 32
	at_places = at_pieces + len(micros)
	at_blocks = at_places + len(places)
	head = struct.pack(">8I", MAGIC_TIL, len(tiles.pieces), len(offsets), at_pieces, at_places, at_blocks, high,
		len(specials))
	path = os.path.join(OUT, file_name)
	with open(path, "wb") as file:
		file.write(head + micros + places + bytes(blocks))
	data = art.read(path)
	checked = check_tiles(file_name, data, tiles, specials)
	return "%s %d bytes: %d blocks of %d bytes, %s" % (file_name, len(data), len(offsets), len(blocks), checked)


def panel(palette_dots):
	data = art.read(os.path.join(ROOT, "ctrlpan/panel8.cel"))
	start, end = struct.unpack_from("<II", data, 4)
	dots, at = [], start
	while at < end:
		run = data[at]
		at += 1
		if run >= 0x80:
			dots += [0] * (256 - run)
		else:
			dots += data[at:at + run]
			at += run
	rows = [dots[i:i + PANEL_WIDTH] for i in range(0, len(dots), PANEL_WIDTH)][:PANEL_HEIGHT][::-1]
	return b"".join(bytes(palette_dots[d] for d in rows[cy * 8 + y][cx * 8:cx * 8 + 8])
		for cy in range(PANEL_HEIGHT // 8) for cx in range(PANEL_WIDTH // 8) for y in range(8))


def pack_screen(job):
	file_name, palette_path = job
	raw = art.read(palette_path)
	palette = [tuple(raw[i:i + 3]) for i in range(0, 768, 3)]
	black = min(range(1, 256), key=lambda i: sum(palette[i]))
	palettes = b"".join(struct.pack(">H", rgb555([c * (LEVELS - 1 - level) // (LEVELS - 1) for c in colour]))
		for level in range(LEVELS) for colour in palette)
	lights = bytearray()
	for level in range(LEVELS):
		for i, colour in enumerate(palette):
			want = [c * (LEVELS - 1 - level) // (LEVELS - 1) for c in colour]
			# 254 isn't a colour of the VDP2's 8 bit sprites but its shadow code (ST-058-R2 section 14.1): what is behind shows.
			near = i if level == 0 and i != 254 else min((j for j in range(1, 256) if j != 254),
				key=lambda j: sum((a - b) ** 2 for a, b in zip(want, palette[j])))
			lights.append(near or black)
	cells = panel([black if i == 0 else i for i in range(256)])
	at_palettes = 20
	at_lights = at_palettes + len(palettes)
	at_panel = at_lights + len(lights)
	data = struct.pack(">5I", MAGIC_SCREEN, at_palettes, at_lights, at_panel, black) + palettes + bytes(lights) + cells
	with open(os.path.join(OUT, file_name), "wb") as file:
		file.write(data)
	return "%s %d bytes: black is %d, panel %d bytes" % (file_name, len(data), black, len(cells))


def main():
	began = time.time()
	os.makedirs(OUT, exist_ok=True)
	work = jobs()
	l1, town = os.path.join(ROOT, "levels/l1data"), os.path.join(ROOT, "levels/towndata")
	tile_jobs = [("L1.TIL", art.Tileset(l1, "l1", PIECE_BLOCKS), os.path.join(l1, "l1s.cel")),
		("TOWN.TIL", art.Tileset(town, "town", TOWN_BLOCKS), os.path.join(town, "towns.cel"))]
	# SCREEN.BIN is l1.pal's, as before; 0 is the town's and 1 to 5 the cathedral's the game picks from.
	screen_jobs = [("SCREEN.BIN", os.path.join(l1, "l1.pal")), ("SCREEN0.BIN", os.path.join(town, "town.pal"))]
	screen_jobs += [("SCREEN%d.BIN" % n, os.path.join(l1, "l1_%d.pal" % n)) for n in range(1, 6)]
	row = "%-13s %9s %9s %6s %6s %8s %8s"
	print(row % ("file", "raw", "packed", "ratio", "frames", "box", "symbols"))
	totals = [0, 0, 0]
	with ThreadPoolExecutor(THREADS) as pool:
		others = [pool.submit(pack_tiles, job) for job in tile_jobs] + [pool.submit(pack_screen, job) for job in screen_jobs]
		for name, raw, size, frames, largest, most in pool.map(pack_art, work):
			print(row % (name, raw, size, "%.1f%%" % (100 * size / raw), frames, "%dx%d" % largest, most), flush=True)
			totals = [totals[0] + raw, totals[1] + size, totals[2] + frames]
		print(row % ("total", totals[0], totals[1], "%.1f%%" % (100 * totals[1] / totals[0]), totals[2], "", ""))
		for where, width in sorted(odd_rows):
			print("%s: frame headers don't agree with a width of %d" % (where, width))
		print("%d .ART files checked" % len(work))
		for other in others:
			print(other.result())
	print("all checks passed, %.1f s" % (time.time() - began))


main()
