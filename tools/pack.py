"""
	Name:         pack.py
	Description:  Makes the measuring disc's two files from the shareware's art: SCENE.BIN (the map, its blocks, the
	              8 palettes of the light, the characters' light tables, the hero's walk, the panel) and ANIM.BIN (the
	              animations, CL2 as the game has them, with each frame's opaque box).
	              Usage: py -3.14t pack.py <extracted folder> <out folder>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos

	Both are big-endian, as the SH-2 reads them. src/scene.h has the same layout.
"""

import os
import struct
import sys
from collections import deque

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art

ROOT, OUT = sys.argv[1], sys.argv[2]
LEVELS = 8
# The megatile the generator puts where the map has none (drlg_l1.cpp).
FLOOR = 13
PIECE_BLOCKS = 10
PANEL_WIDTH, PANEL_HEIGHT = 640, 128
# Diablo's directions, clockwise from the south (engine/direction.hpp), as steps on the map.
STEPS = ((1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1), (1, 0))
# The hero first; the frames' width is the file's (monstdat.tsv, the classes' sprites.tsv).
ANIMATIONS = (("plrgfx/warrior/wld/wldwl.cl2", 96), ("monsters/zombie/zombiew.cl2", 128), ("monsters/skelsd/sklsrw.cl2", 128),
	("monsters/skelaxe/sklaxa.cl2", 128), ("monsters/falspear/phallw.cl2", 128), ("monsters/skelbow/sklbwa.cl2", 128),
	("monsters/falsword/falla.cl2", 128), ("monsters/scav/scavw.cl2", 128))


def rgb555(colour):
	r, g, b = (c >> 3 for c in colour)
	return 0x8000 | b << 10 | g << 5 | r


def align(data, to=4):
	return data + bytes(-len(data) % to)


def block_bytes(kind, data):
	"""A block without the triangles' padding; the runs as they are."""
	if kind in (2, 3):
		rows, _ = art.triangle_rows(data, kind == 2, 31)
		return bytes(d for row in rows for d in row if d is not None)
	if kind in (4, 5):
		rows, at = art.triangle_rows(data, kind == 4, 16)
		return bytes(d for row in rows for d in row if d is not None) + data[at:at + 512]
	return data


def walk(is_open, points):
	"""A closed walk of single steps through the points."""
	path = [points[0]]
	for target in points[1:] + points[:1]:
		start = path[-1]
		before = {start: None}
		queue = deque([start])
		while queue and target not in before:
			at = queue.popleft()
			for dx, dy in STEPS:
				to = (at[0] + dx, at[1] + dy)
				if to in before or not is_open(*to):
					continue
				if dx and dy and not (is_open(at[0] + dx, at[1]) and is_open(at[0], at[1] + dy)):
					continue
				before[to] = at
				queue.append(to)
		assert target in before, target
		leg = []
		while target != start:
			leg.append(target)
			target = before[target]
		path += leg[::-1]
	return path[:-1]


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


def main():
	tiles = art.Tileset(os.path.join(ROOT, "levels/l1data"), "l1", PIECE_BLOCKS)
	width, height, mega = art.read_dun(os.path.join(ROOT, "levels/l1data/sklkng1.dun"))
	pieces = [[0] * (width * 2) for _ in range(height * 2)]
	for my in range(height):
		for mx in range(width):
			four = tiles.megatiles[(mega[my * width + mx] or FLOOR) - 1]
			for i, (dx, dy) in enumerate(((0, 0), (1, 0), (0, 1), (1, 1))):
				pieces[my * 2 + dy][mx * 2 + dx] = four[i]
	width, height = width * 2, height * 2

	blocks, index, offsets = b"", {}, []

	def number(value):
		nonlocal blocks
		if not value:
			return 0
		if value not in index:
			frame, kind = value & 0xFFF, (value & 0x7000) >> 12
			offsets.append(len(blocks))
			index[value] = len(offsets) | kind << 12
			blocks += align(block_bytes(kind, tiles.cel[tiles.offsets[frame - 1]:tiles.offsets[frame]]))
		return index[value]

	used = sorted({p for row in pieces for p in row})
	compact = {p: i for i, p in enumerate(used)}
	micros = b"".join(struct.pack(">10H", *(number(v) for v in tiles.pieces[p])) for p in used)
	grid = b"".join(struct.pack(">H", compact[p]) for row in pieces for p in row)

	# Dot 0 is transparent for the VDP1 and shows the back screen in a plane; a character's black is another one.
	palette = tiles.palette
	black = min(range(1, 256), key=lambda i: sum(palette[i]))
	palettes = b"".join(struct.pack(">H", rgb555([c * (LEVELS - 1 - level) // (LEVELS - 1) for c in colour]))
		for level in range(LEVELS) for colour in palette)
	lights = bytearray()
	for level in range(LEVELS):
		for i, colour in enumerate(palette):
			want = [c * (LEVELS - 1 - level) // (LEVELS - 1) for c in colour]
			near = i if level == 0 else min(range(1, 256), key=lambda j: sum((a - b) ** 2 for a, b in zip(want, palette[j])))
			lights.append(near or black)

	is_open = lambda x, y: 0 <= x < width and 0 <= y < height and not tiles.solid[pieces[y][x]] & 1
	# The largest open part, and six places of it far from one another.
	left, best = {(x, y) for x in range(8, width - 8) for y in range(8, height - 8) if is_open(x, y)}, set()
	while left:
		part, queue = set(), deque([left.pop()])
		while queue:
			at = queue.popleft()
			part.add(at)
			for dx, dy in STEPS[1::2]:
				to = (at[0] + dx, at[1] + dy)
				if to in left:
					left.remove(to)
					queue.append(to)
		best = max(best, part, key=len)
	points = [min(best)]
	while len(points) < 6:
		points.append(max(sorted(best), key=lambda p: min(abs(p[0] - q[0]) + abs(p[1] - q[1]) for q in points)))
	path = walk(lambda x, y: (x, y) in best, points)
	floor = sorted(best)

	parts = [palettes, bytes(lights), micros, grid, struct.pack(">%dI" % (len(offsets) + 1), 0, *offsets), align(blocks),
		align(b"".join(struct.pack("BB", *p) for p in path)), align(b"".join(struct.pack("BB", *p) for p in floor)),
		panel([black if i == 0 else i for i in range(256)])]
	head = [0x44534E45, width, height, len(used), len(offsets), len(path), len(floor)]
	at = (len(head) + len(parts)) * 4
	places = []
	for part in parts:
		places.append(at)
		at += len(align(part))
	scene = struct.pack(">%dI" % (len(head) + len(places)), *head, *places) + b"".join(align(p) for p in parts)
	os.makedirs(OUT, exist_ok=True)
	open(os.path.join(OUT, "SCENE.BIN"), "wb").write(scene)
	print("SCENE.BIN %d bytes: map %dx%d, %d pieces, %d blocks of %d bytes, walk of %d steps, %d open tiles, black is %d %s" %
		(len(scene), width, height, len(used), len(offsets), len(blocks), len(path), len(floor), black, palette[black]))

	animations = []
	largest = 0
	for name, frame_width in ANIMATIONS:
		groups = art.cl2_groups(art.read(os.path.join(ROOT, name)))
		count = len(groups[0])
		table, body = [], b""
		base = 8 + 8 * count * 12
		for group in groups:
			for frame in group:
				rows = art.cl2_decode(frame, frame_width)
				x, y, w, h = art.bounds(rows)
				w = (w + 7) & ~7
				x = min(x, frame_width - w)
				largest = max(largest, w * h)
				# The box from the frame's left and from its bottom; the data after the frame's own header.
				skip = struct.unpack_from("<H", frame)[0]
				table.append(struct.pack(">IHBBBBBB", base + len(body), len(frame) - skip, x, len(rows) - y - h, w, h, 0, 0))
				body += align(frame[skip:])
		animations.append(struct.pack(">II", frame_width, count) + b"".join(table) + body)
	at = 4 + len(animations) * 4
	places = []
	for one in animations:
		places.append(at)
		at += len(one)
	data = struct.pack(">I%dI" % len(places), len(places), *places) + b"".join(animations)
	open(os.path.join(OUT, "ANIM.BIN"), "wb").write(data)
	print("ANIM.BIN %d bytes, %d animations, the largest box %d dots" % (len(data), len(animations), largest))


main()
