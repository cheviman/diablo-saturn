# Name:         padart.py
# Description:  The control pad that the options' CONTROLS page shows, drawn here from its own lines: tools/packtitle.py and tools/packui.py
#               put it in their files, each in its colours. By itself, py -3.14t tools/padart.py, from the project's folder: writes
#               game/padart.h, with the places the C has to know, and a look at it, out/padart.png.
# Version:      0.1.1
# Created:      28-12-2026
# Modified:     31-12-2026 (0.1.1: from any folder)
# Author:       Sebastian Toyos
import math
import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFilter

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import folders

HEADER = folders.own("game/padart.h")
# A multiple of 8: a VDP1 character's width is. The heights are of a picture of 448 rows over 4:3, so a circle is 15/14 as wide as it is high.
WIDTH, HEIGHT = 280, 184
WIDER = 15 / 14
SCALE = 6
# PAL16_GRAY and PAL16_YELLOW (engine/palette.h): 16 shades each, the first the brightest.
GREY, GOLD = 240, 192

BODY, FACE, EDGE, WELL, KEY, WORDS = 44, 58, 176, 26, 84, 236
# By platform.h's order, A B C X Y Z L R: the middle and the half height, in the picture's dots. The shoulders are a shape of their own.
# The keys' letters: their rows.
LETTER = 8
KEYS = [("A", 188, 119, 9), ("B", 211, 108, 9), ("C", 235, 98, 9), ("X", 179, 96, 7), ("Y", 199, 86, 7), ("Z", 220, 77, 7)]
SHOULDERS = [("L", 74, 29), ("R", 206, 29)]


def glyphs():
	"""The letters of the game's menus, brought down to LETTER rows: how much of each dot they cover."""
	with open(folders.upstream("assets/fonts/24-00.clx"), "rb") as f:
		data = f.read()
	count = struct.unpack_from("<I", data)[0]
	places = struct.unpack_from("<%dI" % (count + 1), data, 4)
	out = {}
	for letter in "ABCXYZLR":
		glyph = data[places[ord(letter)]:places[ord(letter) + 1]]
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
		rows = [dots[y:y + width] for y in range(0, len(dots), width)][::-1]
		rows = [row for row in rows if any(dot is not None for dot in row)]
		left = min(x for row in rows for x, dot in enumerate(row) if dot is not None)
		right = max(x for row in rows for x, dot in enumerate(row) if dot is not None) + 1
		big = Image.new("L", (right - left, len(rows)), 0)
		big.putdata([0 if dot is None else 255 for row in rows for dot in row[left:right]])
		out[letter] = big.resize((max(3, round(big.width * LETTER * WIDER / big.height)), LETTER), Image.BOX)
	return out


def curve(points, steps=16):
	"""A closed line through the points (Catmull-Rom's)."""
	out = []
	n = len(points)
	for i in range(n):
		p = [points[(i + k - 1) % n] for k in range(4)]
		for s in range(steps):
			t = s / steps
			out.append(tuple(0.5 * (2 * p[1][k] + (p[2][k] - p[0][k]) * t + (2 * p[0][k] - 5 * p[1][k] + 4 * p[2][k] - p[3][k]) * t * t
			    + (3 * p[1][k] - p[0][k] - 3 * p[2][k] + p[3][k]) * t ** 3) for k in (0, 1)))
	return out


def mirrored(half):
	return half + [(WIDTH - x, y) for x, y in half[::-1] if x != WIDTH / 2]


class Sheet:
	"""Drawn SCALE times larger and brought down: how bright, and how much of a dot is covered."""
	def __init__(self):
		size = (WIDTH * SCALE, HEIGHT * SCALE)
		self.light, self.cover = Image.new("L", size, 0), Image.new("L", size, 0)
		self.pens = ImageDraw.Draw(self.light), ImageDraw.Draw(self.cover)

	def shape(self, points, fill, edge, thick=1.6):
		points = [(x * SCALE, y * SCALE) for x, y in points]
		around = points + points[:2]
		for pen, colours in zip(self.pens, ((fill, edge), (255, 255))):
			pen.polygon(points, fill=colours[0])
			pen.line(around, fill=colours[1], width=round(thick * SCALE), joint="curve")

	def round(self, x, y, r, fill, edge, thick=1.6):
		self.shape([(x + r * WIDER * math.cos(a * math.pi / 48), y + r * math.sin(a * math.pi / 48)) for a in range(96)], fill, edge, thick)

	def down(self):
		size = (WIDTH, HEIGHT)
		return self.light.resize(size, Image.BOX), self.cover.resize(size, Image.BOX)


def shoulder(side):
	half = [(44, 48), (48, 32), (60, 22), (82, 19), (100, 22), (108, 34), (108, 48)]
	return curve(half if side == 0 else [(WIDTH - x, y) for x, y in half])


def outline():
	return curve(mirrored([(140, 37), (112, 38), (86, 33), (56, 38), (30, 60), (13, 96), (8, 136), (17, 165), (39, 176), (64, 168), (92, 147),
	    (118, 137), (140, 135)]))


def base_sheet():
	sheet = Sheet()
	# The cable, the shoulders behind the shell, and the shell.
	sheet.shape([(136, 0), (144, 0), (144, 22), (149, 40), (131, 40), (136, 22)], BODY, EDGE, 1.2)
	for side in (0, 1):
		sheet.shape(shoulder(side), KEY, EDGE)
	sheet.shape(outline(), BODY, EDGE, 2)
	sheet.shape(curve(mirrored([(140, 47), (100, 47), (62, 50), (38, 70), (25, 102), (24, 128), (40, 146), (68, 144), (96, 131), (120, 124), (140, 123)])), FACE, 92, 1)
	# The cross in its well.
	x, y = 74, 98
	sheet.round(x, y, 26, WELL, 120, 1.2)
	a, b = 6.5, 19
	cross = [(-a, -b), (a, -b), (a, -a), (b, -a), (b, a), (a, a), (a, b), (-a, b), (-a, a), (-b, a), (-b, -a), (-a, -a)]
	sheet.shape([(x + px * WIDER, y + py) for px, py in cross], KEY, EDGE, 1.4)
	# START.
	sheet.shape([(140 + 11 * math.cos(i * math.pi / 24), 100 + 4 * math.sin(i * math.pi / 24)) for i in range(48)], KEY, EDGE, 1.2)
	for _, x, y, r in KEYS:
		sheet.round(x, y, r, KEY, EDGE)
	return sheet


def boxes():
	"""Where each key is: x and width of 8 in 8, y and height."""
	out = []
	for _, x, y, r in KEYS:
		half = math.ceil((r + 2) * WIDER)
		left = x - half
		out.append((left, y - r - 2, (2 * half + 1 + 7) & ~7, 2 * r + 5))
	for side in (0, 1):
		points = shoulder(side)
		left = math.floor(min(p[0] for p in points)) - 2
		width = (math.ceil(max(p[0] for p in points)) + 2 - left + 7) & ~7
		out.append((left, 15, width, 36))
	return out


def letter(light, glyph, x, y, lit=False):
	"""The letter over the picture, bright, or dark on a lit key. Its thin strokes cover part of a dot: they are given some more."""
	top, left = y - glyph.height // 2, x - glyph.width // 2
	for dy in range(glyph.height):
		for dx in range(glyph.width):
			covered = min(255, glyph.getpixel((dx, dy)) * 3 // 2)
			behind = light.getpixel((left + dx, top + dy))
			light.putpixel((left + dx, top + dy), behind + ((1 if lit else WORDS) - behind) * covered // 255)


def pictures():
	"""The pad, and each key lit, as rows of how bright a dot is (1 to 255) or None: nothing there."""
	page = glyphs()
	names = [key[0] for key in KEYS] + [key[0] for key in SHOULDERS]
	middles = [key[1:3] for key in KEYS] + [key[1:3] for key in SHOULDERS]

	def rows(light, cover, box):
		x0, y0, width, height = box
		return [[max(1, light.getpixel((x, y))) if x < WIDTH and cover.getpixel((x, y)) >= 128 else None for x in range(x0, x0 + width)] for y in range(y0, y0 + height)]

	light, cover = base_sheet().down()
	for name, (x, y) in zip(names, middles):
		letter(light, page[name], x, y)
	out = [rows(light, cover, (0, 0, WIDTH, HEIGHT))]
	for i, box in enumerate(boxes()):
		sheet = Sheet()
		if i < len(KEYS):
			_, x, y, r = KEYS[i]
			sheet.round(x, y, r, 190, 255, 2.2)
		else:
			sheet.shape(shoulder(i - len(KEYS)), 190, 255, 2.2)
		light, cover = sheet.down()
		if i >= len(KEYS):
			# The shell is before the shoulders.
			shell = Sheet()
			shell.shape(outline(), 255, 255, 2)
			shell = shell.down()[1]
			cover = Image.composite(Image.new("L", cover.size, 0), cover, shell.point(lambda v: 255 if v >= 128 else 0))
		letter(light, page[names[i]], *middles[i], True)
		out.append(rows(light, cover, box))
	return out


def indexed(palette, black):
	"""pictures() in the colours that the game's palettes share, a grey for the pad and its gold for what is lit: rows of indexes, None nothing.
	254 and 255 aren't colours for the VDP1 and the VDP2 (tools/packui.py)."""
	def bright(i):
		return (palette[i * 3] * 299 + palette[i * 3 + 1] * 587 + palette[i * 3 + 2] * 114) / 1000
	def table(first, last):
		return [min([black, *range(first, last)], key=lambda i: abs(bright(i) - value)) for value in range(256)]
	grey, gold = table(GREY, GREY + 14), table(GOLD, GOLD + 16)
	return [[[None if dot is None else (gold if n else grey)[dot] for dot in row] for row in rows] for n, rows in enumerate(pictures())]


def header():
	text = """/**
 *    Name:         padart.h
 *    Description:  Where the pad of the CONTROLS page has its keys. Written by tools/padart.py, which draws it.
 *    Version:      0.1.0
 *    Created:      28-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdint.h>

#define PADART_WIDTH	%d
#define PADART_HEIGHT	%d
#define PADART_KEYS	%d

/* A key lit, over the pad: by platform.h's order, A B C X Y Z L R. */
static const struct { uint8_t x, y, width, height; } PADART_LIT[PADART_KEYS] = {
""" % (WIDTH, HEIGHT, len(boxes()))
	text += "".join("\t{ %d, %d, %d, %d },\n" % box for box in boxes()) + "};\n"
	return text


def check():
	"""The packers' pictures and the C's places are the same ones."""
	with open(HEADER, encoding="utf-8") as f:
		assert f.read() == header(), "game/padart.h isn't what tools/padart.py says: run it"


def main():
	with open(HEADER, "w", encoding="utf-8", newline="\n") as f:
		f.write(header())
	made = pictures()
	sheet = Image.new("RGB", (WIDTH * 3, HEIGHT * 3 + 120), (0, 0, 0))
	def put(rows, x0, y0, tint):
		for y, row in enumerate(rows):
			for x, dot in enumerate(row):
				if dot is not None:
					sheet.putpixel((x0 + x, y0 + y), tuple(dot * t // 255 for t in tint))
	for n in range(9):
		x0, y0 = (n % 3) * WIDTH, (n // 3) * HEIGHT
		put(made[0], x0, y0, (230, 230, 230))
		if n:
			box = boxes()[n - 1]
			put(made[n], x0 + box[0], y0 + box[1], (255, 214, 120))
	os.makedirs(folders.LOOK, exist_ok=True)
	sheet.save(os.path.join(folders.LOOK, "padart.png"))
	print("%s, out/padart.png; %s" % (HEADER, " ".join("%dx%d" % box[2:] for box in boxes())))


if __name__ == "__main__":
	main()
