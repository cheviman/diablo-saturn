"""
	Name:         art.py
	Description:  Diablo's art formats: the level's CEL blocks, pieces (MIN), megatiles (TIL) and maps (DUN), and the
	              CL2 animations. A picture is a list of rows of palette indices, None where it is transparent.
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos

	The formats are the ones DevilutionX documents (Source/levels/dun_tile.hpp, Source/utils/cl2_to_clx.cpp).
"""

import struct

BLOCK = 32
CL2_DIRECTIONS = 8
FILL_LIMIT = 65


def words(data):
	return struct.unpack("<%dH" % (len(data) // 2), data[:len(data) // 2 * 2])


def read(path):
	with open(path, "rb") as file:
		return file.read()


def triangle_rows(data, left, count):
	"""The rows of a triangle from the bottom, with the file's 2 padding bytes in the even ones."""
	rows, at = [], 0
	for i in range(count):
		width = 2 * (i + 1) if i < 16 else 2 * (31 - i)
		if left and i % 2 == 0:
			at += 2
		dots = list(data[at:at + width])
		at += width
		if not left and i % 2 == 0:
			at += 2
		blank = [None] * (BLOCK - width)
		rows.append(blank + dots if left else dots + blank)
	return rows, at


def decode_block(kind, data):
	"""A level block as 32 rows from the top."""
	if kind == 0:
		rows = [list(data[i * BLOCK:(i + 1) * BLOCK]) for i in range(BLOCK)]
	elif kind == 1:
		rows, at = [], 0
		for _ in range(BLOCK):
			row = []
			while len(row) < BLOCK:
				run = data[at]
				at += 1
				if run >= 0x80:
					row += [None] * (256 - run)
				else:
					row += data[at:at + run]
					at += run
			rows.append(row)
	elif kind in (2, 3):
		rows, _ = triangle_rows(data, kind == 2, 31)
		rows.append([None] * BLOCK)
	else:
		rows, at = triangle_rows(data, kind == 4, 16)
		rows += [list(data[at + i * BLOCK:at + (i + 1) * BLOCK]) for i in range(16)]
	return rows[::-1]


class Tileset:
	def __init__(self, folder, name, blocks):
		self.cel = read("%s/%s.cel" % (folder, name))
		count = struct.unpack_from("<I", self.cel)[0]
		self.offsets = struct.unpack_from("<%dI" % (count + 1), self.cel, 4)
		self.count = count
		raw = words(read("%s/%s.min" % (folder, name)))
		self.blocks = blocks
		# mt[0] and mt[1] are the bottom pair, as SetDungeonMicros has them.
		self.pieces = [[raw[p + blocks - 2 + (i & 1) - (i & ~1)] for i in range(blocks)]
			for p in range(0, len(raw) - blocks + 1, blocks)]
		raw = words(read("%s/%s.til" % (folder, name)))
		self.megatiles = [raw[i:i + 4] for i in range(0, len(raw) - 3, 4)]
		self.solid = read("%s/%s.sol" % (folder, name))
		raw = read("%s/%s.pal" % (folder, name))
		self.palette = [tuple(raw[i:i + 3]) for i in range(0, 768, 3)]
		self.cache = {}

	def block(self, value):
		if value not in self.cache:
			frame = value & 0xFFF
			data = self.cel[self.offsets[frame - 1]:self.offsets[frame]]
			self.cache[value] = decode_block((value & 0x7000) >> 12, data)
		return self.cache[value]


def read_dun(path):
	"""The map's megatiles (1 the first, 0 none) and its size in megatiles."""
	raw = words(read(path))
	width, height = raw[0], raw[1]
	return width, height, raw[2:2 + width * height]


def cl2_groups(data):
	"""The animation's frames by direction: a list of lists of bytes."""
	first = struct.unpack_from("<I", data)[0]
	starts = struct.unpack_from("<8I", data) if first == CL2_DIRECTIONS * 4 else (0,)
	groups = []
	for start in starts:
		count = struct.unpack_from("<I", data, start)[0]
		offsets = struct.unpack_from("<%dI" % (count + 1), data, start + 4)
		groups.append([data[start + offsets[i]:start + offsets[i + 1]] for i in range(count)])
	return groups


def cl2_decode(frame, width):
	"""A CL2 frame as rows from the top."""
	at = struct.unpack_from("<H", frame)[0]
	dots = []
	while at < len(frame):
		run = frame[at]
		at += 1
		if run < 0x80:
			dots += [None] * run
		else:
			run = 256 - run
			if run > FILL_LIMIT:
				dots += [frame[at]] * (run - FILL_LIMIT)
				at += 1
			else:
				dots += frame[at:at + run]
				at += run
	dots += [None] * (-len(dots) % width)
	return [dots[i:i + width] for i in range(0, len(dots), width)][::-1]


def bounds(rows):
	"""The box of the opaque dots: x, y, width, height."""
	lines = [y for y, row in enumerate(rows) if any(dot is not None for dot in row)]
	if not lines:
		return 0, 0, 0, 0
	left = min(next(x for x, dot in enumerate(rows[y]) if dot is not None) for y in lines)
	right = max(len(rows[y]) - next(x for x, dot in enumerate(reversed(rows[y])) if dot is not None) for y in lines)
	return left, lines[0], right - left, lines[-1] - lines[0] + 1
