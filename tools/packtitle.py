# Name:         packtitle.py
# Description:  Makes data/disc/TITLE.BIN, what game/title.c shows, from the shareware's art and the original's fonts: py -3.14t -I
#               tools/packtitle.py, from the project's folder (PIL). With --show it also reads TITLE.BIN back, by the rules of the C,
#               and writes a PNG of each state to out/title/.
# Version:      0.1.1
# Created:      26-12-2026
# Modified:     31-12-2026 (0.1.1: its folders are tools/folders.py's, for make_disc.py)
# Author:       Sebastian Toyos
#
# The file, big-endian; every block is an LZ4 block (Janus's bcl_lz4_decompress() reads them):
#   header       HEADER below: the places on the screen and how many of each there is
#   sprites      SPRITES entries: place in the dots block, width (a multiple of 8, the VDP1's), height
#   blocks       3 + FRAMES entries: place in the file, packed size, size: the picture, the sprites' dots, the options' letters, the logo's
#                frames
#   colours      256 of the picture, then 256 of the sprites, RGB555 as colour RAM mode 1 takes them
#   the blocks
# A logo frame is its two halves one after the other, each a VDP1 character of its own: one can be 504 dots wide at most
# (CMDSIZE, ST-013-R3 7.7).
import os
import struct
import sys
from concurrent.futures import ThreadPoolExecutor

from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import padart
import folders

OUT = "TITLE.BIN"
SCREEN_WIDTH, SCREEN_HEIGHT = 640, 448

# The picture: title.pcx's rows from PICTURE_FROM on, at the top of the screen. The rest is black, and the credit line is left out.
PICTURE_FROM, PICTURE_HEIGHT = 12, 292
LOGO_FRAMES, LOGO_HEIGHT_SOURCE = 15, 216
LOGO_Y = 116
LOGO_LEFT = 280		# the left half's width
# The lines' centres.
MENU_Y, MENU_PITCH, SHARE_Y = 333, 31, 428
FOCUS_GAP = 22		# between the widest line and a pentagram
FOCUS_FRAMES, FOCUS_SIZE, FOCUS_WIDTH = 8, 42, 48

# The room game/title.c is given, and what its in-place unpacking needs of it (place_check).
ROOM = 0x200000
# The file's blocks: the picture, the words, the logo's frames and the options' letters.
BLOCK_LOGO, BLOCK_FONT = 2, 2 + LOGO_FRAMES
FILE_MOST = 700 * 1024

# The options' letters, as Janus's text.h takes them (game/title.c's font_t).
SHADES = 16		# text.h's glyphs have 4 bits a dot, and 0 is nothing
# ASCII's letters and Latin-1's; of these only the ones Spanish has keep their dots.
GLYPHS = [chr(c) for c in range(32, 127)] + [chr(c) for c in range(0xA0, 0x100)]
ACCENTS = "áéíóúüñÁÉÍÓÚÜÑ¿¡"
# The menu, by language.
MENUS = (("CONTINUE", "NEW GAME", "OPTIONS"), ("CONTINUAR", "NUEVA PARTIDA", "OPCIONES"))
# The CONTROLS page's: the pad at the left, and its lines beside it.
PAD_LEFT, PAD_LINES_LEFT, PAD_LINES_WIDTH = 32, 324, 280
# The menus' own gold and silver are too dark for small letters on a television: these are the game's, by the town's palette.
LETTERS_PALETTE = "levels/towndata/town.pal"

HEADER = struct.Struct(">4s16H")
SPRITE = struct.Struct(">I2H")
BLOCK = struct.Struct(">3I")


def lz4(data):
	"""LZ4's block format, the longest match of the last 64 tried (as tools/packui.py's)."""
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
	# The format's own rule: the last match starts 12 bytes before the end, and the last 5 are literals.
	last_start, last_end = size - 12, size - 5
	while i < last_start:
		best, back = 0, 0
		at = head.get(data[i:i + 4], -1)
		tries = 64
		while at >= 0 and i - at < 65536 and tries:
			length = 4
			while i + length + 32 <= last_end and data[at + length:at + length + 32] == data[i + length:i + length + 32]:
				length += 32
			while i + length < last_end and data[at + length] == data[i + length]:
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
		# A long run's inner places are all the same: its ends are enough.
		for k in range(i, i + best):
			if best < 64 or k < i + 16 or k >= i + best - 16:
				keep(k)
		i += best
		plain = i
	literals = size - plain
	out.append(min(literals, 15) << 4)
	if literals >= 15:
		more(literals - 15)
	out += data[plain:]
	return bytes(out)


def unlz4(data, size):
	out = bytearray()
	i = 0
	def more(value):
		nonlocal i
		if value == 15:
			while True:
				byte = data[i]
				i += 1
				value += byte
				if byte != 255:
					break
		return value
	while i < len(data):
		token = data[i]
		i += 1
		length = more(token >> 4)
		out += data[i:i + length]
		i += length
		if i >= len(data):
			break
		back = data[i] | data[i + 1] << 8
		i += 2
		for _ in range(more(token & 15) + 4):
			out.append(out[-back])
	assert len(out) == size, (len(out), size)
	return bytes(out)


def rgb555(colour):
	r, g, b = colour
	return 0x8000 | (b >> 3) << 10 | (g >> 3) << 5 | (r >> 3)


def pcx(name):
	image = Image.open(folders.spawn("ui_art/" + name + ".pcx"))
	raw = image.getpalette()
	colours = [tuple(raw[i:i + 3]) for i in range(0, len(raw), 3)]
	colours += [(0, 0, 0)] * (256 - len(colours))
	return image.width, image.height, image.tobytes(), colours


def font(name):
	"""The glyphs of a CLX font's page 00: (width, rows from the top), a dot None or its index."""
	with open(folders.upstream("assets/fonts/" + name + ".clx"), "rb") as f:
		data = f.read()
	count = struct.unpack_from("<I", data)[0]
	places = struct.unpack_from("<%dI" % (count + 1), data, 4)
	glyphs = []
	for i in range(count):
		glyph = data[places[i]:places[i + 1]]
		at, width = struct.unpack_from("<2H", glyph)
		dots = []
		while at < len(glyph):
			control = glyph[at]
			at += 1
			if control < 0x80:
				dots += [None] * control
			elif control < 0xBF:
				dots += [glyph[at]] * (0xBF - control)
				at += 1
			else:
				dots += glyph[at:at + 256 - control]
				at += 256 - control
		rows = [dots[y:y + width] for y in range(0, len(dots), width)] if width else []
		glyphs.append((width, rows[::-1]))
	return glyphs


def line(text, glyphs, translation, colours, spacing):
	"""A line of text as rows of colours (None: nothing), trimmed to what it draws."""
	height = max(len(glyphs[ord(c)][1]) for c in text)
	rows = [[] for _ in range(height)]
	for n, c in enumerate(text):
		width, glyph = glyphs[ord(c)]
		for y in range(height):
			row = glyph[y] if y < len(glyph) else [None] * width
			rows[y] += [None if dot is None else colours[translation[dot]] for dot in row]
			if n + 1 < len(text):
				rows[y] += [None] * spacing
	used = [y for y, row in enumerate(rows) if any(dot is not None for dot in row)]
	left = min(x for row in rows for x, dot in enumerate(row) if dot is not None)
	right = max(x for row in rows for x, dot in enumerate(row) if dot is not None)
	return [row[left:right + 1] for row in rows[used[0]:used[-1] + 1]]


def translation(name):
	with open(folders.upstream("assets/fonts/" + name + ".trn"), "rb") as f:
		return f.read()


class Colours:
	"""The sprites' palette: 0 is transparent; 254 and 255 are left out (the VDP2's shadow code and the VDP1's end code)."""
	def __init__(self):
		self.list = [0x8000]
		self.places = {}

	def place(self, colour):
		value = rgb555(colour)
		if value not in self.places:
			self.places[value] = len(self.list)
			self.list.append(value)
			assert len(self.list) <= 254, "too many colours for the sprites"
		return self.places[value]


def character(rows, width, colours):
	"""Rows of colours as a VDP1 character of this width, centred."""
	left = (width - len(rows[0])) // 2
	out = bytearray()
	for row in rows:
		full = [None] * left + row + [None] * (width - left - len(row))
		out += bytes(0 if dot is None else colours.place(dot) for dot in full)
	return bytes(out)


def letters(colours):
	"""The options' font as Janus's text.h has one: the characters, their glyphs, the two tables from shade to colour, the widths and the
	glyphs, every one in a box of the same size."""
	page = font("24-00")
	kept = [(ord(c), page[ord(c)]) for c in GLYPHS if c < "\x7f" or c in ACCENTS]
	rows = max(len(glyph) for _, (_, glyph) in kept)
	used = [y for y in range(rows) if any(dot is not None for _, (_, glyph) in kept if y < len(glyph) for dot in glyph[y])]
	shades = sorted({dot for _, (_, glyph) in kept for row in glyph for dot in row if dot is not None})
	assert len(shades) < SHADES, len(shades)
	number = {None: 0, **{shade: i + 1 for i, shade in enumerate(shades)}}
	with open(folders.spawn(LETTERS_PALETTE), "rb") as f:
		raw = f.read()
	height = used[-1] + 1 - used[0]
	# A glyph is a character of the VDP1's: a multiple of 8 dots across, and of 32 bytes in all (CMDSRCA).
	across = max(width for _, (width, _) in kept) + 7 & ~7
	down = height
	while across * down // 2 % 32:
		down += 1
	dots = bytearray()
	for _, (width, glyph) in kept:
		for y in range(used[0], used[0] + down):
			row = [number[dot] for dot in (glyph[y] if y < len(glyph) else [])]
			row += [0] * (across - len(row))
			dots += bytes(row[x] << 4 | row[x + 1] for x in range(0, across, 2))
	tables = []
	for name in ("white", "buttonface"):
		table = translation(name)
		tables += ([0] + [colours.place(tuple(raw[table[shade] * 3:table[shade] * 3 + 3])) for shade in shades] + [0] * SHADES)[:SHADES]
	count = len(kept)
	out = struct.pack(">4H%dI%dH%dH" % (count, count, len(tables)), count, across, down, across * down // 2, *(c for c, _ in kept), *range(count), *tables)
	out += bytes(width for _, (width, _) in kept) + bytes(-count % 4)
	return out + dots, height


def build():
	colours = Colours()

	# The picture, its own palette: dot 0 is what the VDP2 sees through, so black takes another number.
	width, height, dots, picture_colours = pcx("title")
	assert width == SCREEN_WIDTH and PICTURE_FROM + PICTURE_HEIGHT <= height
	black = next(i for i in range(1, 256) if picture_colours[i] == picture_colours[dots[0]] and sum(picture_colours[i]) < 8)
	picture = dots[PICTURE_FROM * width:(PICTURE_FROM + PICTURE_HEIGHT) * width].replace(b"\0", bytes([black]))

	# The logo: green (the first dot's number) is nothing. Cut to what any frame draws.
	logo_width, logo_height, dots, logo_colours = pcx("logo")
	assert logo_height == LOGO_FRAMES * LOGO_HEIGHT_SOURCE
	clear = dots[0]
	frames = [[dots[(f * LOGO_HEIGHT_SOURCE + y) * logo_width:(f * LOGO_HEIGHT_SOURCE + y + 1) * logo_width] for y in range(LOGO_HEIGHT_SOURCE)]
	    for f in range(LOGO_FRAMES)]
	drawn = [(x, y) for frame in frames for y, row in enumerate(frame) for x, dot in enumerate(row) if dot != clear]
	x0, x1 = min(p[0] for p in drawn), max(p[0] for p in drawn) + 1
	y0, y1 = min(p[1] for p in drawn), max(p[1] for p in drawn) + 1
	# Each half is a character, and one begins at each 32 bytes: the left one is LOGO_LEFT, 8 x 35, across.
	y1 += -(y1 - y0) % 4
	frames = [frame + [bytes([clear]) * logo_width] * (y1 - len(frame)) for frame in frames]
	cut_width = (x1 - x0 + 7) & ~7
	right_width = cut_width - LOGO_LEFT
	assert 0 < right_width <= 504
	table = {dot: 0 if dot == clear else colours.place(logo_colours[dot]) for dot in sorted({d for frame in frames for row in frame for d in row})}
	logo = []
	for frame in frames:
		rows = [bytes(table[dot] for dot in row[x0:x1]) + bytes(cut_width - (x1 - x0)) for row in frame[y0:y1]]
		logo.append(b"".join(row[:LOGO_LEFT] for row in rows) + b"".join(row[LOGO_LEFT:] for row in rows))

	# The words, in the original's fonts and colours: gold for the menu (mainmenu.cpp's ColorUiGold), silver for SHAREWARE.
	big, small = font("42-00"), font("24-00")
	gold, silver = translation("goldui"), translation("grayui")
	lines = [line(text, big, gold, picture_colours, 3) for menu in MENUS for text in menu]
	lines.insert(3, line("SHAREWARE", small, silver, picture_colours, 6))
	sprites, small_dots = [], bytearray()
	def sprite(rows, width):
		sprites.append((len(small_dots), width, len(rows)))
		small_dots.extend(character(rows, width, colours))
		# A character begins at each 32 bytes (CMDSRCA, ST-013-R3 6.5).
		small_dots.extend(bytes(-len(small_dots) % 32))
	for rows in lines[:4]:
		sprite(rows, (len(rows[0]) + 7) & ~7)

	width, height, dots, focus_colours = pcx("focus42")
	assert width == FOCUS_SIZE and height == FOCUS_FRAMES * FOCUS_SIZE
	clear = dots[0]
	for f in range(FOCUS_FRAMES):
		sprite([[None if dots[(f * FOCUS_SIZE + y) * width + x] == clear else focus_colours[dots[(f * FOCUS_SIZE + y) * width + x]]
		    for x in range(width)] for y in range(FOCUS_SIZE)], FOCUS_WIDTH)
	for rows in lines[4:]:
		sprite(rows, (len(rows[0]) + 7) & ~7)

	# The pad of the CONTROLS page, and its keys lit.
	padart.check()
	with open(folders.spawn(LETTERS_PALETTE), "rb") as f:
		raw = f.read()
	for rows in padart.indexed(raw, 0):
		sprite([[None if dot is None else tuple(raw[dot * 3:dot * 3 + 3]) for dot in row] for row in rows], len(rows[0]))

	text, text_height = letters(colours)
	halves = [max(len(rows[0]) for rows in menu) // 2 for menu in (lines[:3], lines[4:])]
	focus = [SCREEN_WIDTH // 2 - half - FOCUS_GAP - FOCUS_WIDTH for half in halves] + [SCREEN_WIDTH // 2 + half + FOCUS_GAP for half in halves]
	header = HEADER.pack(b"TTL1", (SCREEN_WIDTH - (x1 - x0)) // 2, LOGO_Y + y0, LOGO_LEFT, right_width, y1 - y0, PICTURE_HEIGHT, black,
	    MENU_Y, MENU_PITCH, SHARE_Y, *focus, len(sprites), text_height)

	plain = [picture, bytes(small_dots)] + logo + [text]
	with ThreadPoolExecutor(16) as pool:
		packed = list(pool.map(lz4, plain))
	for one, data in zip(packed, plain):
		assert unlz4(one, len(data)) == data

	palettes = struct.pack(">256H", *map(rgb555, picture_colours))
	palettes += struct.pack(">256H", *(colours.list + [0x8000] * (256 - len(colours.list))))
	at = HEADER.size + len(sprites) * SPRITE.size + len(plain) * BLOCK.size + len(palettes)
	at = (at + 3) & ~3
	blocks, body = b"", bytearray()
	for one, data in zip(packed, plain):
		blocks += BLOCK.pack(at + len(body), len(one), len(data))
		body += one + bytes(-len(one) % 4)
	out = header + b"".join(SPRITE.pack(*s) for s in sprites) + blocks + palettes
	out += bytes(at - len(out)) + body
	assert len(out) <= FILE_MOST, len(out)
	place_check(out, plain)
	folders.disc_write(OUT, out)
	print("%s: %d bytes; %d colours in the sprites; logo %d x %d, %d bytes a frame; picture %d packed, words %d, logo %d" % (OUT, len(out),
	    len(colours.list), x1 - x0, y1 - y0, len(logo[0]), len(packed[0]), len(packed[1]), sum(map(len, packed[BLOCK_LOGO:BLOCK_FONT]))))
	print("the options' letters: %d rows, %d bytes, %d packed" % (text_height, len(text), len(packed[BLOCK_FONT])))


def place_check(data, plain):
	"""game/title.c reads the file to the room's end and unpacks from the room's start: nothing unpacked may reach what is not read
	yet. The picture and the words go to the start each, the logo's frames one after the other, and the options' letters after them."""
	load = ROOM - ((len(data) + 2047) & ~2047)
	entries = HEADER.unpack_from(data)[-2]
	at = HEADER.size + entries * SPRITE.size
	places = [BLOCK.unpack_from(data, at + i * BLOCK.size)[0] for i in range(len(plain))]
	frames = [(i + 1) * len(plain[BLOCK_LOGO]) for i in range(LOGO_FRAMES)]
	ends = [len(plain[0]), len(plain[1])] + frames + [((frames[-1] + 3) & ~3) + len(plain[BLOCK_FONT])]
	for i, (place, end) in enumerate(zip(places, ends)):
		assert end <= load + place, "block %d would be unpacked over itself: %d, %d" % (i, end, load + place)


def show():
	"""TITLE.BIN back into pictures, by the header's places and the C's rules alone."""
	with open(folders.disc(OUT), "rb") as f:
		data = f.read()
	(magic, logo_x, logo_y, left_width, right_width, logo_height, picture_height, black, menu_y, menu_pitch, share_y, english_left,
	    spanish_left, english_right, spanish_right, count, text_height) = HEADER.unpack_from(data)
	assert magic == b"TTL1"
	at = HEADER.size
	sprites = [SPRITE.unpack_from(data, at + i * SPRITE.size) for i in range(count)]
	at += count * SPRITE.size
	blocks = [BLOCK.unpack_from(data, at + i * BLOCK.size) for i in range(BLOCK_FONT + 1)]
	at += len(blocks) * BLOCK.size
	palettes = struct.unpack_from(">512H", data, at)
	def colour(value):
		return tuple(((value >> shift) & 31) << 3 for shift in (0, 5, 10))
	parts = [unlz4(data[place:place + packed], size) for place, packed, size in blocks]
	back = Image.new("RGB", (SCREEN_WIDTH, SCREEN_HEIGHT), (0, 0, 0))
	full = parts[0] + bytes([black]) * (SCREEN_WIDTH * (SCREEN_HEIGHT - picture_height))
	back.putdata([colour(palettes[dot]) for dot in full])

	def put(image, dots, width, height, x, y):
		for row in range(height):
			for column in range(width):
				dot = dots[row * width + column]
				if dot and 0 <= x + column < SCREEN_WIDTH and 0 <= y + row < SCREEN_HEIGHT:
					image.putpixel((x + column, y + row), colour(palettes[256 + dot]))

	def put_sprite(image, n, x, y):
		place, width, height = sprites[n]
		put(image, parts[1][place:place + width * height], width, height, x, y)

	def centred(image, n, y):
		put_sprite(image, n, (SCREEN_WIDTH - sprites[n][1]) // 2, y - sprites[n][2] // 2)

	folder = os.path.join(folders.LOOK, "title")
	os.makedirs(folder, exist_ok=True)
	for name, choice, frame, spin in (("continue", 0, 0, 0), ("newgame", 1, 5, 3), ("first", 1, 9, 0), ("continuar", 1, 2, 0)):
		spanish = name == "continuar"
		focus_left, focus_right = (spanish_left, spanish_right) if spanish else (english_left, english_right)
		image = back.copy()
		dots = parts[BLOCK_LOGO + frame]
		put(image, dots[:left_width * logo_height], left_width, logo_height, logo_x, logo_y)
		put(image, dots[left_width * logo_height:], right_width, logo_height, logo_x + left_width, logo_y)
		first = 1 if name == "first" else 0
		for line in range(first, 3):
			y = menu_y + first * menu_pitch // 2 + (line - first) * menu_pitch
			centred(image, line + (4 + FOCUS_FRAMES if spanish else 0), y)
			if line == choice:
				put_sprite(image, 4 + spin, focus_left, y - FOCUS_SIZE // 2)
				put_sprite(image, 4 + spin, focus_right, y - FOCUS_SIZE // 2)
		centred(image, 3, share_y)
		image.save(os.path.join(folder, name + ".png"))
		print("out/title/%s.png" % name)
	# The options' CONTROLS page, by game/title.c's numbers, with C chosen.
	image = back.point(lambda value: max(0, value - 110))
	letters_part = parts[BLOCK_FONT]
	count, across, down, size = struct.unpack_from(">4H", letters_part)
	chars = struct.unpack_from(">%dI" % count, letters_part, 8)
	tables = struct.unpack_from(">%dH" % (2 * SHADES), letters_part, 8 + 6 * count)
	widths = letters_part[8 + 6 * count + 4 * SHADES:][:count]
	letter_dots = letters_part[8 + 6 * count + 4 * SHADES + (count + 3 & ~3):]
	def width_of(text):
		return sum(widths[chars.index(ord(c))] + 1 for c in text)
	def write(text, x, y, gold):
		for c in text:
			n = chars.index(ord(c))
			glyph = bytes(dot for byte in letter_dots[n * size:(n + 1) * size] for dot in (byte >> 4, byte & 15))
			put(image, bytes(tables[gold * SHADES + dot] for dot in glyph), across, down, x, y - text_height // 2)
			x += widths[n] + 1
	from packlang import OWN
	rows = [("A", "Attack, talk"), ("B", "Use, pick up"), ("C", "Cast spell"), ("X", "Healing potion"), ("Y", "Mana potion"), ("Z", "Inventory"),
	    ("L", "Stand ground"), ("R", "Other spell"), ("Original controls", None), ("Back", None)]
	y, chosen, pad = (SCREEN_HEIGHT - 46 - 9 * 30) // 2, 2, 4 + FOCUS_FRAMES + 3
	pad_y = y + 46 + (7 * 30 - padart.HEIGHT) // 2
	put_sprite(image, pad, PAD_LEFT, pad_y)
	put_sprite(image, pad + 1 + chosen, PAD_LEFT + padart.boxes()[chosen][0], pad_y + padart.boxes()[chosen][1])
	write(OWN["Controls"], (SCREEN_WIDTH - width_of(OWN["Controls"])) // 2, y, True)
	y += 46
	for i, (label, value) in enumerate(rows):
		gold = i == chosen
		if value is None:
			write(OWN[label], PAD_LINES_LEFT + (PAD_LINES_WIDTH - width_of(OWN[label])) // 2, y, gold)
		else:
			value = OWN.get(value, value)
			value = "< %s >" % value if gold else value
			write(label, PAD_LINES_LEFT, y, gold)
			write(value, PAD_LINES_LEFT + PAD_LINES_WIDTH - width_of(value), y, gold)
		y += 30
	image.save(os.path.join(folder, "options.png"))


if __name__ == "__main__":
	if "--show" not in sys.argv[1:] or not os.path.exists(folders.disc(OUT)) or "--build" in sys.argv[1:]:
		build()
	if "--show" in sys.argv[1:]:
		show()
