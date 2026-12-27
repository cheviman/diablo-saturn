"""
	Name:         scene.py
	Description:  A dungeon scene of the shareware's art as the Saturn would show it: the map in 8 x 8 cells whose
	              palette (8 levels) is the light, the characters over it cut by the walls in front of them. Writes
	              the same scene at 640 x 448 and at 320 x 224, and what is drawn in each.
	              Usage: py -3.14t scene.py <extracted folder> <out folder>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art
from PIL import Image

ROOT, OUT = sys.argv[1], sys.argv[2]
# The megatile the generator puts where the map has none (drlg_l1.cpp).
FLOOR = 13
LEVELS = 8
PANEL = 128
CELL = 8
# The hero's light radius at the start of the game is 10 tiles; a tile is 64 x 32 dots.
LIGHT_RADIUS = 10


def load_map(tiles, path):
	width, height, mega = art.read_dun(path)
	pieces = {}
	for my in range(height):
		for mx in range(width):
			tile = mega[my * width + mx] or FLOOR
			if not tile:
				continue
			four = tiles.megatiles[tile - 1]
			for i, (dx, dy) in enumerate(((0, 0), (1, 0), (0, 1), (1, 1))):
				pieces[mx * 2 + dx, my * 2 + dy] = four[i]
	return width * 2, height * 2, pieces


def compose(tiles, pieces, origin, size):
	"""The map's dots and, for each, the row (x + y) of the wall that drew it, -1 for the floor."""
	width, height = size
	dots = [[0] * width for _ in range(height)]
	depth = [[-1] * width for _ in range(height)]
	drawn = 0
	for (x, y), piece in sorted(pieces.items(), key=lambda item: (item[0][0] + item[0][1], item[0][0])):
		sx, sy = (x - y) * 32 - origin[0], (x + y) * 16 - origin[1]
		if sx <= -64 or sx >= width or sy <= -32 or sy - 32 * 5 >= height:
			continue
		for i, value in enumerate(tiles.pieces[piece]):
			if not value:
				continue
			left, top = sx + 32 * (i & 1), sy - 32 * (i >> 1)
			if top <= -32 or top >= height or left <= -32 or left >= width:
				continue
			drawn += 1
			# The bottom pair's triangles are the floor.
			wall = -1 if i < 2 and (value & 0x7000) >> 12 in (2, 3) else x + y
			for r, row in enumerate(tiles.block(value)):
				if not 0 <= top + r < height:
					continue
				for c, dot in enumerate(row):
					if dot is not None and 0 <= left + c < width:
						dots[top + r][left + c] = dot
						depth[top + r][left + c] = wall
	return dots, depth, drawn


def character(path, width, direction, frame):
	return art.cl2_decode(art.cl2_groups(art.read(path))[direction][frame], width)


def view(tiles, pieces, hero, cast, size, name):
	width, height = size
	scene = height - PANEL if height == 448 else height - 32
	centre = ((hero[0] - hero[1]) * 32 + 32, (hero[0] + hero[1]) * 16 + 16)
	origin = (centre[0] - width // 2, centre[1] - scene // 2)
	dots, depth, drawn = compose(tiles, pieces, origin, (width, scene))
	image = Image.new("RGB", size)
	put = image.load()
	for y in range(scene):
		for x in range(width):
			cx, cy = (x & ~7) + 4, (y & ~7) + 4
			dx, dy = (cx - width // 2) / 64, (cy - scene // 2) / 32
			far = min(1, ((dx * dx + dy * dy) * 2) ** 0.5 / LIGHT_RADIUS)
			level = min(LEVELS - 1, int(far * LEVELS))
			colour = tiles.palette[dots[y][x]]
			put[x, y] = tuple(c * (LEVELS - 1 - level) // (LEVELS - 1) for c in colour)
	sprite_dots, shown = 0, 0
	for path, frame_width, position, direction, frame in sorted(cast, key=lambda c: c[2][0] + c[2][1]):
		rows = character(path, frame_width, direction, frame)
		left = (position[0] - position[1]) * 32 - (frame_width - 64) // 2 - origin[0]
		bottom = (position[0] + position[1]) * 16 + 32 - origin[1]
		tx, ty = (left + frame_width / 2 - width / 2) / 64, (bottom - 16 - scene / 2) / 32
		light = max(0, 1 - ((tx * tx + ty * ty) * 2) ** 0.5 / LIGHT_RADIUS)
		_, _, w, h = art.bounds(rows)
		if left + frame_width > 0 and left < width and bottom > 0 and bottom - h < scene:
			shown += 1
			sprite_dots += ((w + 7) & ~7) * h
		for r, row in enumerate(rows):
			y = bottom - len(rows) + r
			for c, dot in enumerate(row):
				x = left + c
				if dot is None or not (0 <= x < width and 0 <= y < scene) or depth[y][x] > position[0] + position[1]:
					continue
				put[x, y] = tuple(int(v * light) for v in tiles.palette[dot])
	image.save(os.path.join(OUT, name + ".png"))
	print("%s: view %dx%d, %d blocks, %d characters of %d dots" % (name, width, scene, drawn, shown, sprite_dots))
	return image


def main():
	tiles = art.Tileset(os.path.join(ROOT, "levels/l1data"), "l1", 10)
	width, height, pieces = load_map(tiles, os.path.join(ROOT, "levels/l1data/sklkng1.dun"))
	print("map %dx%d, %d pieces" % (width, height, len(pieces)))
	open_at = lambda x, y: (x, y) in pieces and not tiles.solid[pieces[x, y]] & 1
	# The hero stands where most of the tiles around are floor.
	room = lambda x, y: sum(open_at(x + dx, y + dy) for dx in range(-5, 6) for dy in range(-5, 6))
	hero = max(((x, y) for x in range(width) for y in range(height) if open_at(x, y)), key=lambda p: (room(*p), p))
	monsters = os.path.join(ROOT, "monsters")
	kinds = [("skelsd/sklsrw.cl2", 128), ("skelaxe/sklaxa.cl2", 128), ("zombie/zombiew.cl2", 128), ("skelbow/sklbwa.cl2", 128),
		("falspear/phallw.cl2", 128), ("scav/scavw.cl2", 128)]
	cast = [(os.path.join(ROOT, "plrgfx/warrior/wld/wldat.cl2"), 128, hero, 0, 6)]
	places = [(2, 0), (0, 2), (2, 2), (-2, 1), (1, -3), (4, 1), (1, 4), (-3, -2), (4, 4), (-4, 2), (3, -4), (-1, -4)]
	for i, (dx, dy) in enumerate(places):
		at = (hero[0] + dx, hero[1] + dy)
		if open_at(*at):
			path, frame_width = kinds[i % len(kinds)]
			# Directions go clockwise from south; the ones around the hero look at it.
			angle = {(1, 1): 4, (1, 0): 3, (0, 1): 5, (-1, 0): 7, (0, -1): 1, (-1, -1): 0, (1, -1): 2, (-1, 1): 6}
			sign = lambda v: (v > 0) - (v < 0)
			cast.append((os.path.join(monsters, path), frame_width, at, angle[sign(dx), sign(dy)], i % 6))
	high = view(tiles, pieces, hero, cast, (640, 448), "scene-640x448")
	low = view(tiles, pieces, hero, cast, (320, 224), "scene-320x224")
	pair = Image.new("RGB", (1300, 448), (60, 60, 60))
	pair.paste(high, (0, 0))
	pair.paste(low.resize((640, 448), Image.NEAREST), (660, 0))
	pair.save(os.path.join(OUT, "scene-both.png"))


main()
