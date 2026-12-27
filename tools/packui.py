# Name:         packui.py
# Description:  Makes data/disc/UI.BIN, what game/ui.cpp draws with, in the block logic/assets.cpp reads (packlogic.py's): py
#               tools/packui.py, from the project's folder, after sh logic/ui-pc.sh in WSL (the character panel's background is made by
#               the original's own code there). In both languages: the panel's buttons are painted once for each, and the
#               rest of the words are written by the game, with the accents in the fonts.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
import csv
import os
import re
import struct
import subprocess
import sys
import zlib

sys.path.insert(0, "tools")
from mpq import Archive

SOURCE = "upstream/devilutionx/Source/"
OWN = "upstream/devilutionx/assets/"
OUT = "data/disc/UI.BIN"
TRANSPARENT = -1
# A side panel is unpacked by way of game/ui.cpp's Scratch, which keeps its last 8192 dots.
REACH = 8192

game = Archive("data/spawn.mpq")
palette = open("data/spawn/levels/l1data/l1_1.pal", "rb").read()
def read(path):
	with open(path, "rb") as f:
		return f.read()


# As dark as can be in every palette of these levels, the town's too: 223 (20 of 765). l1.pal's darkest is a brown in the town.
PALETTES = [read("data/spawn/levels/" + name) for name in ["l1data/l1.pal", "towndata/town.pal"] + ["l1data/l1_%d.pal" % i for i in range(1, 6)]]
BLACK = min(range(1, 256), key=lambda i: max(sum(p[i * 3:i * 3 + 3]) for p in PALETTES))

# Beyond ASCII, the letters that Translations/es.po has (tools/packlang.py checks it).
ACCENTS = "áéíóúüñÁÉÍÓÚÜÑ¿¡ä©"

# In a sprite of 8 bits 254 isn't a colour but the VDP2's shadow code (ST-058-R2 section 14.1): what is behind shows. DARK is the
# nearest one in every palette that none of the windows' art uses (counted: 111, at most 10 of 255 away), so that the code that works by
# index (the slots' colours, the fonts' tables) still knows it from the others.
SHADOW = 254
DARK = 111
# The row of a button where its letters begin, by the painted ones.
BUTTON_TEXT = 0

def solid(data):
	return bytes(DARK if v == SHADOW else v or BLACK for v in data)

def cel_frames(name, widths):
	"""The frames of a CEL as (width, rows from the top); a dot is TRANSPARENT or its index, an opaque 0 already BLACK."""
	cel = game.read(name.replace("/", "\\") + ".cel")
	count = struct.unpack_from("<I", cel)[0]
	places = struct.unpack_from("<%dI" % (count + 1), cel, 4)
	frames = []
	for i in range(count):
		at, end = places[i], places[i + 1]
		if struct.unpack_from("<H", cel, at)[0] == 10:
			at += 10
		width = widths[i] if isinstance(widths, list) else widths
		rows = []
		while at < end:
			row = []
			while len(row) < width:
				value = cel[at]
				at += 1
				if value >= 128:
					row += [TRANSPARENT] * (256 - value)
				else:
					row += [dot or BLACK for dot in cel[at:at + value]]
					at += value
			rows.append(row)
		frames.append((width, rows[::-1]))
	return frames

def clx_frame(width, rows):
	out = bytearray(struct.pack("<3H", 6, width, len(rows)))
	clear = 0
	def gap():
		nonlocal clear
		while clear > 0:
			out.append(min(clear, 127))
			clear -= min(clear, 127)
	for row in reversed(rows):
		x = 0
		while x < width:
			if row[x] == TRANSPARENT:
				clear += 1
				x += 1
				continue
			gap()
			end = x
			while end < width and row[end] != TRANSPARENT:
				end += 1
			while x < end:
				same = x
				while same < end and row[same] == row[x]:
					same += 1
				if same - x >= 3:
					length = min(same - x, 63)
					out += bytes((0xBF - length, row[x]))
				else:
					stop = x
					while stop < end and stop - x < 65 and not (stop + 2 < end and row[stop] == row[stop + 1] == row[stop + 2]):
						stop += 1
					length = stop - x
					out.append(256 - length)
					out += bytes(row[x:stop])
				x += length
	gap()
	return bytes(out)

def clx_list(frames):
	at = 4 + 4 * (len(frames) + 1)
	places = [at]
	for frame in frames:
		places.append(places[-1] + len(frame))
	return struct.pack("<I%dI" % len(places), len(frames), *places) + b"".join(frames)

def cel(name, widths):
	return clx_black(clx_list([clx_frame(w, rows) for w, rows in cel_frames(name, widths)]))

def dots(frame):
	"""A frame as raw dots, 0 where it is transparent."""
	return bytes(0 if dot == TRANSPARENT else dot for row in frame[1] for dot in row)

def clx_black(data):
	"""A CLX list with its opaque 0 made BLACK, and its 254 DARK."""
	out = bytearray(data)
	count = struct.unpack_from("<I", out)[0]
	places = struct.unpack_from("<%dI" % (count + 1), out, 4)
	for i in range(count):
		at, end = places[i] + struct.unpack_from("<H", out, places[i])[0], places[i + 1]
		while at < end:
			control = out[at]
			at += 1
			if control < 128:
				continue
			length = 1 if control < 0xBF else 256 - control
			for k in range(at, at + length):
				out[k] = solid(out[k:k + 1])[0]
			at += length
	return bytes(out)

def font(name, used=None):
	"""A font's page 00. Only the glyphs in `used` (printable ASCII and ACCENTS if None) keep their dots; a blank one keeps its width."""
	data = clx_black(read(OWN + "fonts/" + name + ".clx"))
	count = struct.unpack_from("<I", data)[0]
	places = struct.unpack_from("<%dI" % (count + 1), data, 4)
	if used is None:
		used = "".join(map(chr, range(32, 127))) + ACCENTS
	glyphs = []
	for i in range(count):
		glyph = data[places[i]:places[i + 1]]
		if chr(i) not in used:
			width = struct.unpack_from("<H", glyph, 2)[0]
			glyph = struct.pack("<3H", 6, width, 1) + bytes([127] * (width // 127)) + (bytes([width % 127]) if width % 127 else b"")
		glyphs.append(glyph)
	return clx_list(glyphs)

def lz4(data, reach=65535):
	"""LZ4's block format, the longest match of the last 64 tried, none from farther back than `reach`."""
	size = len(data)
	head, before = {}, [0] * size
	def keep(i):
		if i + 4 <= size:
			key = data[i:i + 4]
			before[i] = head.get(key, -1)
			head[key] = i
	out = bytearray()
	def more(value):
		while value >= 255:
			out.append(255)
			value -= 255
		out.append(value)
	i = plain = 0
	while i < size:
		best, back = 0, 0
		at = head.get(data[i:i + 4], -1) if i + 4 <= size else -1
		tries = 64
		while at >= 0 and i - at <= reach and tries:
			length = 4
			while i + length < size and data[at + length] == data[i + length]:
				length += 1
			if length > best:
				best, back = length, i - at
			at = before[at]
			tries -= 1
		if best < 4:
			keep(i)
			i += 1
			continue
		literals = i - plain
		out.append(min(literals, 15) << 4 | min(best - 4, 15))
		if literals >= 15:
			more(literals - 15)
		out += data[plain:i]
		out += bytes((back & 255, back >> 8))
		if best - 4 >= 15:
			more(best - 4 - 15)
		for k in range(i, i + best):
			keep(k)
		i += best
		plain = i
	literals = size - plain
	out.append(min(literals, 15) << 4)
	if literals >= 15:
		more(literals - 15)
	out += data[plain:]
	return bytes(out)

def deflate(data, before=b""):
	stream = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zdict=before) if before else zlib.compressobj(9, zlib.DEFLATED, -15, 9)
	return stream.compress(data) + stream.flush()

# The frames of the spells a game of the shareware can name (SpellID 0 to 36; the later ones are Hellfire's), and the blank one.
def icon_frames_used():
	text = read(SOURCE + "panels/spell_icons.cpp").decode()
	order = re.search(r"enum class SpellIcon[^{]*\{(.*?)\};", read(SOURCE + "panels/spell_icons.cpp").decode() if "enum class SpellIcon" in text else read(SOURCE + "panels/spell_icons.hpp").decode(), re.S)[1]
	names = re.findall(r"^\s*(\w+),", order, re.M)
	table = re.findall(r"/\* SpellID::(\w+)\s*\*/ SpellIcon::(\w+),", text)
	return {names.index(icon) for _, icon in table[:37]}, names.index("Empty")

def icons(name, width, used, blank):
	frames = [dots(f) for f in cel_frames(name, width)]
	base = frames[blank]
	packed = [deflate(f, base) if i in used else b"" for i, f in enumerate(frames)]
	at = 4 + 4 * (len(frames) + 1) + len(base)
	places = [at]
	for one in packed:
		places.append(places[-1] + len(one))
	return struct.pack(">I%dI" % len(places), len(frames), *places) + base + b"".join(packed)

def item_pictures():
	"""By cursor id: the pad's cursors, and the pictures of the items the shareware's two levels can see: the base items up to
	level 16 (the most a shop of the original offers to a low character) and the uniques up to level 6."""
	widths = [int(x) for x in read(OWN + "data/inv/objcurs-widths.txt").split()]
	frames = cel_frames("data/inv/objcurs", widths)
	body = read(SOURCE + "tables/itemdat.h").decode()
	body = body[body.index("enum item_cursor_graphic"):]
	body = body[body.index("{") + 1:body.index("};")]
	ids, value = {}, 0
	for line in body.split("\n"):
		found = re.match(r"\s*ICURS_(\w+)\s*(?:=\s*(\d+))?", line)
		if found:
			value = int(found[2]) if found[2] else value
			ids[found[1]] = value
			value += 1
	def table(name):
		return list(csv.DictReader(open(OWN + "txtdata/items/" + name, encoding="utf-8"), delimiter="\t"))
	base = table("itemdat.tsv")
	column = [c for c in base[0] if "cursor" in c.lower()][0]
	# Rows 62 to 70 are Hellfire's.
	names = {row[column] for i, row in enumerate(base) if not 62 <= i <= 70 and int(row["minMonsterLevel"] or 0) <= 16}
	names |= {row["cursorGraphic"] for row in table("unique_itemdat.tsv") if row["cursorGraphic"] and int(row["minLevel"]) <= 6}
	# CURSOR_FIRSTITEM is 12, and a cursor id is its frame and one.
	wanted = set(range(1, 12)) | {12 + ids[n] for n in names if n in ids}
	chunks = []
	for cursor in range(len(frames) + 1):
		if cursor in wanted and 0 < cursor:
			frame = clx_black(clx_list([clx_frame(*frames[cursor - 1])]))[12:]
			assert len(frame) <= 8192
			chunks.append(struct.pack(">H", len(frame)) + deflate(frame))
		else:
			chunks.append(b"")
	at = 4 + 4 * (len(chunks) + 1)
	places = [at]
	for one in chunks:
		places.append(places[-1] + len(one))
	return struct.pack(">I%dI" % len(places), len(chunks), *places) + b"".join(chunks)

def block_read(path):
	data = read(path)
	files = {}
	for i in range(struct.unpack_from(">I", data)[0]):
		name, start, size = struct.unpack_from(">3I", data, 4 + 12 * i)
		files[data[name:data.index(b"\0", name)].decode()] = data[start:start + size]
	return files

def block_write(path, files):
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
	with open(path, "wb") as f:
		f.write(struct.pack(">I", len(names)) + entries + body)
	assert block_read(path) == files

def trns():
	files = {}
	for name in sorted(os.listdir(OWN + "fonts")):
		if name.endswith(".trn"):
			files["fonts/" + name] = bytes([0]) + solid(read(OWN + "fonts/" + name)[1:])
	return files

def character_background():
	"""The original's LoadCharPanel, run by the test's build in WSL over a block with what it reads."""
	files = block_read("data/disc/LOGIC2.BIN")
	for name in ("charbg", "boxleftend", "boxmiddle", "boxrightend"):
		files["data/%s.clx" % name] = clx_black(read(OWN + "data/%s.clx" % name))
	files["fonts/12-00.clx"] = font("12-00")
	files.update(trns())
	os.makedirs("build", exist_ok=True)
	block_write("build/ui-bake.bin", files)
	with open("build/ui-bake.txt", "w", newline="\n") as f:
		f.write("seed 1\n")
	here = os.getcwd().replace("\\", "/")
	here = "/mnt/" + here[0].lower() + here[2:]
	subprocess.run(["wsl", "-e", "sh", "-c", "cd '%s' && UI_BAKE=build/ui-char.raw UI_DRAW=0 ~/diablo-ui/ui_pc build/ui-bake.bin data/disc/TABLES.BIN build/ui-bake.txt 1 > build/ui-bake.log 2>&1" % here],
		check=True)
	picture = read("build/ui-char.raw")
	assert len(picture) == 320 * 352
	return picture

def buttons(panel):
	"""The panel's six buttons, by language: how many, their width and height, each one's place on the panel, and their dots. The
	Spanish ones are made as the original's LoadMainPanel makes its own: an empty button, clean where the word goes, and the word."""
	import packtitle
	width, height = 63, 19
	places = [(9, 9), (9, 35), (9, 75), (9, 101), (560, 9), (560, 35)]
	words, frames = ("personaje", "misiones", "mapa", "menú", "inv", "hechizos"), (0, 1, 1, 0, 1, 0)
	places = [(x + 4, y + 17) for x, y in places]
	head = bytes((len(places), width, height, 0)) + b"".join(struct.pack(">2H", *place) for place in places)
	english = b"".join(bytes(dot for row in panel[1][y:y + height] for dot in row[x:x + width]) for x, y in places)
	letters = packtitle.font("12-00")
	empty, clean = (clx_dots(clx_black(read(OWN + "data/%s.clx" % name))) for name in ("panel8buc", "dirtybuc"))
	colours = [read(OWN + "fonts/%s.trn" % name) for name in ("black", "buttonface")]
	spanish = b""
	for word, frame in zip(words, frames):
		rows = [list(row) for row in empty[frame]]
		def long(spacing):
			return sum(letters[ord(c)][0] + spacing for c in word) - spacing
		spacing = 2 if long(2) <= 38 else 1
		while long(spacing) > width - 4:
			spacing -= 1
		left = (width - long(spacing)) // 2
		for y, row in enumerate(clean[frame]):
			for x in range(long(spacing)):
				if row[x] is not None:
					rows[7 + y][left + x] = row[x]
		for table, down in zip(colours, (1, 0)):
			x = left
			for c in word:
				glyph_width, glyph = letters[ord(c)]
				for y, row in enumerate(glyph):
					for column, dot in enumerate(row):
						if dot is not None and 0 <= y + BUTTON_TEXT + down < height:
							rows[y + BUTTON_TEXT + down][x + column] = solid([table[dot]])[0]
				x += glyph_width + spacing
		spanish += bytes(dot for row in rows for dot in row)
	return {"buttons/en": head + english, "buttons/es": head + spanish}

def clx_dots(data):
	"""A CLX list's frames as rows from the top, None where nothing is."""
	count = struct.unpack_from("<I", data)[0]
	places = struct.unpack_from("<%dI" % (count + 1), data, 4)
	frames = []
	for i in range(count):
		at, width, _ = struct.unpack_from("<3H", data, places[i])
		at, end, out = places[i] + at, places[i + 1], []
		while at < end:
			control = data[at]
			at += 1
			if control < 0x80:
				out += [None] * control
			elif control < 0xBF:
				out += [data[at]] * (0xBF - control)
				at += 1
			else:
				out += data[at:at + 256 - control]
				at += 256 - control
		frames.append([out[y:y + width] for y in range(0, len(out), width)][::-1])
	return frames

def panel_dots(name):
	frame = cel_frames(name, 320)[0]
	assert len(frame[1]) == 352
	return solid(0 if dot == TRANSPARENT else dot for row in frame[1] for dot in row)

def infra(table):
	"""The colours of what can't be used: DARK's is 254's."""
	return table[:DARK] + table[SHADOW:SHADOW + 1] + table[DARK + 1:]

def main():
	panel = cel_frames("ctrlpan/panel8", 640)[0]
	assert len(panel[1]) == 144, len(panel[1])
	bulbs = cel_frames("ctrlpan/p8bulbs", 88)
	assert all(len(rows) == 88 for _, rows in bulbs), [len(rows) for _, rows in bulbs]
	dot = clx_list([clx_frame(1, [[TRANSPARENT]])])
	used, blank = icon_frames_used()

	files = {
		"black": bytes([BLACK, DARK]),
		"panel": dots(panel),
		"bulbs/life": lz4(dots(bulbs[0])),
		"bulbs/mana": lz4(dots(bulbs[1])),
		"bg/inv": lz4(panel_dots("data/inv/inv"), REACH),
		"bg/quest": lz4(panel_dots("data/quest"), REACH),
		"bg/spellbk": lz4(panel_dots("data/spellbk"), REACH),
		"bg/char": lz4(solid(character_background()), REACH),
		"icons/large": icons("ctrlpan/spelicon", 56, used, blank),
		"icons/small": icons("data/spelli2", 37, used, blank),
		"items": item_pictures(),
		"data/dot.clx": dot,
		"data/spellbk.clx": dot,
		"data/spellbkb.clx": cel("data/spellbkb", 76),
		"data/charbut.clx": cel("data/charbut", [95] + [41] * 8),
		"data/pentspn2.clx": cel("data/pentspn2", 12),
		"data/textslid.clx": cel("data/textslid", 12),
		"data/textbox.clx": cel("data/textbox", 591),
		"data/textbox2.clx": cel("data/textbox2", 271),
		"items/duricons.clx": cel("items/duricons", 32),
		"fonts/12-00.clx": font("12-00"),
		"fonts/24-00.clx": font("24-00"),
		"fonts/30-00.clx": font("30-00"),
		# 42 is only the death's and the pause's words.
		"fonts/42-00.clx": font("42-00", "You have diedHas muertoPausea?"),
		**buttons(panel),
		"plrgfx/infra.trn": bytes([0]) + solid(infra(read("data/spawn/plrgfx/infra.trn")))[1:],
	}
	files.update(trns())
	os.makedirs("data/disc", exist_ok=True)
	block_write(OUT, files)
	groups = {}
	for name, data in files.items():
		key = "fonts/*.trn" if name.endswith(".trn") and name.startswith("fonts/") else name
		groups[key] = groups.get(key, 0) + len(data)
	for name, size in sorted(groups.items(), key=lambda g: -g[1]):
		print("%8d %s" % (size, name))
	print("%s: %d entries, %d bytes, read back; black is %d, 254 is %d" % (OUT, len(files), os.path.getsize(OUT), BLACK, DARK))

main()
