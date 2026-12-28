# Name:         orbs.py
# Description:  The life's and the mana's orbs with the statues that hold them, cut out of the original's panel, for tools/packui.py,
#               which leaves a look at them in out/orbs/orbs.png.
# Version:      0.1.0
# Created:      28-12-2026
# Author:       Sebastian Toyos
import os

from PIL import Image, ImageDraw

# game/ui.h's UI_ORB_*. A VDP1 character's width is a multiple of 8. The statue's last rows go out of the screen by its bottom.
WIDTH, HEIGHT, ROWS = 112, 136, 83
# The small ones, in the HUD's plane under a window.
SMALL_WIDTH, SMALL_HEIGHT, SMALL_ROWS = 36, 44, 27
# The first row of the panel's picture that has something of an orb.
TOP = 4
# Where each picture begins in the panel, and the orb's middle in it.
PLACES = {"life": (85, 54.5), "mana": (452, 51.5)}
MIDDLE, RADIUS = 45, 42.6
SMOOTH = 4

# The statues' edges, in dots of the pictures with the panel's rows: the panel has them on stone of the same greys, so no colour
# tells them apart. A wing of the demon's is the other one's mirror.
WING = [(94, 34), (102, 30), (109, 25), (105, 33), (103, 39), (107, 42), (112, 43), (107, 47), (104, 52), (105, 56), (111, 62), (106, 64),
	(101, 65), (99, 70), (100, 78), (95, 76), (92, 80), (91, 90), (88, 85), (85, 81), (79, 82), (71, 88), (65, 86)]
DEMON = [(41, 80), (35, 83), (29, 88), (24, 95), (26, 104), (31, 103), (38, 108), (40, 112), (42, 122), (42, 143), (67, 143), (67, 122),
	(68, 112), (67, 106), (69, 101), (77, 102), (79, 96), (75, 90), (69, 85), (67, 80)]
ANGEL = [(41, 86), (38, 95), (38, 103), (46, 105), (44, 115), (40, 130), (37, 143), (70, 143), (66, 125), (62, 110), (62, 105), (69, 103),
	(69, 93), (66, 86)]

# What every level's palette has the same (engine/palette.h's PAL16 ones), less 254, the VDP2's shadow code, and 255.
SHARED = range(160, 254)
# With the plain red and blue ones too, the 8 shades of PAL8_BLUE and PAL8_RED.
LIQUIDS = range(128, 254)


def mask(which):
	big = Image.new("L", (WIDTH * SMOOTH, (TOP + HEIGHT) * SMOOTH))
	draw = ImageDraw.Draw(big)

	def shape(points):
		draw.polygon([((x + .5) * SMOOTH, (y + .5) * SMOOTH) for x, y in points], fill=255)

	def round_(kind, box, *angles):
		kind([v * SMOOTH for v in box], *angles, fill=255)

	middle = PLACES[which][1]
	round_(draw.ellipse, (middle - 42.5, 3.5, middle + 42.5, 87))
	if which == "life":
		shape(WING)
		shape([(111 - x, y) for x, y in WING])
		shape(DEMON)
	else:
		round_(draw.pieslice, (4.5, -2, 99, 92.5), -8, 184)
		shape(ANGEL)
	return big.resize((WIDTH, TOP + HEIGHT), Image.BOX)


def nearest(palette, colour, among=SHARED):
	return min(among, key=lambda i: sum((a - b) ** 2 for a, b in zip(palette[i * 3:i * 3 + 3], colour)))


def pictures(panel, palette):
	"""Each one full and with nothing in it, its first ROWS rows alone, as rows of indices, None where nothing is; and the table that
	gives the liquid's edge its colours."""
	out = {}
	for which, (left, middle) in PLACES.items():
		cover = mask(which)
		full = [[panel[y][left + x] if cover.getpixel((x, y)) > 127 and panel[y][left + x] >= 0 else None for x in range(WIDTH)] for y in range(TOP, TOP + HEIGHT)]
		empty = [list(row) for row in full[:ROWS]]
		for y, row in enumerate(empty):
			for x, dot in enumerate(row):
				far = ((x - middle) ** 2 + (y + TOP - MIDDLE) ** 2) ** .5
				if dot is None or far >= RADIUS:
					continue
				colour = palette[dot * 3:dot * 3 + 3]
				most = max(colour)
				# The statue's head is in front of the glass: it is grey and gold, and the liquids aren't.
				if y + TOP > 63 and most > 40 and (colour[1] > most * .6 if which == "life" else colour[0] > most * .6):
					continue
				# Dark glass, lighter at its edge. The original's empty one shows the panel's stone, which isn't behind it here.
				grey = 12 + int(max(0, far - 30) * 2.6) + (most // 2 if most > 130 else most // 8)
				row[x] = nearest(palette, (grey, grey, grey + 3))
		out[which] = full, empty
	edge = []
	for i in range(256):
		colour = palette[i * 3:i * 3 + 3]
		most = max(colour)
		# A grey is the statue's.
		bright = i in LIQUIDS and most - min(colour) >= 12
		edge.append(nearest(palette, [min(255, c * 2 + 30 * (c == most)) for c in colour], LIQUIDS) if bright else i)
	return out, edge


def smaller(rows, palette, liquid):
	"""A whole picture in SMALL_WIDTH x SMALL_HEIGHT."""
	big = Image.new("RGBA", (WIDTH, HEIGHT))
	big.putdata([(0, 0, 0, 0) if dot is None else (*palette[dot * 3:dot * 3 + 3], 255) for row in rows for dot in row])
	small = big.resize((SMALL_WIDTH, SMALL_HEIGHT), Image.LANCZOS)

	def dot(red, green, blue, cover):
		if cover < 128:
			return None
		# The liquids are dots of their colour among black ones, and their mean is nearly a grey: they get it back.
		if liquid and red > 2 * green:
			red, green, blue = min(255, red * 3 // 2), green // 2, blue // 2
		elif liquid and blue > green * 3 // 2:
			red, green, blue = red // 3, green // 3, min(255, blue * 9 // 4)
		return nearest(palette, (red, green, blue), LIQUIDS)

	return [[dot(*small.getpixel((x, y))) for x in range(SMALL_WIDTH)] for y in range(SMALL_HEIGHT)]


def packed(panel, palette, solid):
	"""The file: life full, life empty, mana full, mana empty, the four small ones, and the edge's table. `solid` makes the dots that a
	sprite can have."""
	found, edge = pictures(panel, palette)
	data = b""

	def add(*pictures):
		nonlocal data
		data += b"".join(bytes([0]) if dot is None else solid([dot]) for rows in pictures for row in rows for dot in row)

	for full, empty in found.values():
		add(full, empty)
	for full, empty in found.values():
		add(smaller(full, palette, True), smaller(empty + full[ROWS:], palette, False)[:SMALL_ROWS])
	assert len(data) == 2 * WIDTH * (HEIGHT + ROWS) + 2 * SMALL_WIDTH * (SMALL_HEIGHT + SMALL_ROWS)
	return data + bytes(edge)


def show(data, palette, levels, path):
	"""The pictures as the game shows them, at these levels of 0 to ROWS."""
	sheet = Image.new("RGB", (len(levels) * 2 * (WIDTH + 8) * 3, (HEIGHT + SMALL_HEIGHT) * 3), (70, 60, 90))
	at = 0
	for width, height, rows, top in ((WIDTH, HEIGHT, ROWS, 0), (SMALL_WIDTH, SMALL_HEIGHT, SMALL_ROWS, HEIGHT * 3)):
		size = width * (height + rows)
		show_size(data[at:at + 2 * size], data[-256:], palette, [level * rows // ROWS for level in levels], sheet, width, height, rows, top)
		at += 2 * size
	os.makedirs(os.path.dirname(path), exist_ok=True)
	sheet.save(path)


def show_size(data, edge, palette, levels, sheet, WIDTH, HEIGHT, ROWS, place):
	size = WIDTH * (HEIGHT + ROWS)
	for n, (which, level) in enumerate((which, level) for which in range(2) for level in levels):
		one = Image.new("RGBA", (WIDTH, HEIGHT))
		for at in range(WIDTH * HEIGHT):
			y = at // WIDTH
			dot, top = data[which * size + at], ROWS - level
			if y < ROWS and y <= top and level < ROWS:
				bare = data[which * size + WIDTH * HEIGHT + at]
				dot = edge[dot] if y == top and bare != dot else bare
			if dot:
				one.putpixel((at % WIDTH, y), tuple(palette[dot * 3:dot * 3 + 3]) + (255,))
		one = one.resize((WIDTH * 3, HEIGHT * 3), Image.NEAREST)
		sheet.paste(one, (n * (WIDTH + 8) * 3, place), one)
