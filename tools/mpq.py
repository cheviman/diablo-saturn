"""
	Name:         mpq.py
	Description:  Reads Diablo's MPQ archives (version 0: PKWARE implode, encrypted sectors) and writes the files
	              the names of DevilutionX's source lead to. Usage: py -I mpq.py <archive> <source tree> <out folder>
	              py -I mpq.py --names <archive> <source tree> writes tools/spawn_names.txt, the names that are there, which is
	              what make_disc.py goes by: a player has no source tree.
	Version:      0.2.0
	Created:      26-12-2026
	Modified:     31-12-2026 (0.2.0: the list of names)
	Author:       Sebastian Toyos

	The archive keeps hashes, not names, so the names come from the source's strings and from the tables that build
	them (monsters, the hero's armour, weapon and action letters). A name the archive doesn't have is skipped.
	The decompressor follows the format as zlib's contrib/blast describes it (Mark Adler), written again here.
"""

import os
import re
import struct
import sys
import time
import zlib
from concurrent.futures import ThreadPoolExecutor

LITERAL = [11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8, 9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24,
	12, 11, 7, 9, 11, 12, 6, 7, 22, 5, 7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12, 8, 12, 5,
	38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27, 44, 253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45,
	12, 61, 12, 45, 44, 173]
LENGTH = [2, 35, 36, 53, 38, 23]
DISTANCE = [2, 20, 53, 230, 247, 151, 248]
BASE = [3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264]
EXTRA = [0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8]
END_OF_STREAM = 519
CODE_BITS = 13
NAMES = os.path.join(os.path.dirname(os.path.abspath(__file__)), "spawn_names.txt")

FLAG_IMPLODE = 0x100
FLAG_COMPRESS = 0x200
FLAG_ENCRYPTED = 0x10000
FLAG_FIX_KEY = 0x20000
FLAG_SINGLE = 0x1000000
FLAG_EXISTS = 0x80000000


def code_table(packed):
	"""A table by the next 13 bits (the first bit read is bit 0) of (symbol, bits), from run-length packed lengths."""
	lengths = []
	for byte in packed:
		lengths += [byte & 15] * ((byte >> 4) + 1)
	table = [None] * (1 << CODE_BITS)
	first = 0
	for bits in range(1, CODE_BITS + 1):
		for symbol, length in enumerate(lengths):
			if length != bits:
				continue
			# The stream holds the code's bits inverted, the highest first.
			value = 0
			for i in range(bits):
				if not (first >> (bits - 1 - i)) & 1:
					value |= 1 << i
			for high in range(1 << (CODE_BITS - bits)):
				table[value | (high << bits)] = (symbol, bits)
			first += 1
		first <<= 1
	return table


LITERAL_TABLE = code_table(LITERAL)
LENGTH_TABLE = code_table(LENGTH)
DISTANCE_TABLE = code_table(DISTANCE)


def explode(data):
	coded, window = data[0], data[1]
	hold = int.from_bytes(data[2:], "little")
	# One big integer is slow to shift, so the bits are taken from a 64-bit view that is refilled.
	position = 0
	source = data[2:] + bytes(16)
	out = bytearray()

	def peek(count):
		start = position >> 3
		return (int.from_bytes(source[start:start + 4], "little") >> (position & 7)) & ((1 << count) - 1)

	del hold
	while True:
		if peek(1):
			position += 1
			symbol, bits = LENGTH_TABLE[peek(CODE_BITS)]
			position += bits
			length = BASE[symbol] + peek(EXTRA[symbol])
			position += EXTRA[symbol]
			if length == END_OF_STREAM:
				return bytes(out)
			low = 2 if length == 2 else window
			symbol, bits = DISTANCE_TABLE[peek(CODE_BITS)]
			position += bits
			distance = (symbol << low) + peek(low) + 1
			position += low
			for _ in range(length):
				out.append(out[-distance])
		else:
			position += 1
			if coded:
				symbol, bits = LITERAL_TABLE[peek(CODE_BITS)]
				position += bits
				out.append(symbol)
			else:
				out.append(peek(8))
				position += 8


def crypt_table():
	table = [0] * 0x500
	seed = 0x100001
	for i in range(0x100):
		for j in range(5):
			seed = (seed * 125 + 3) % 0x2AAAAB
			high = (seed & 0xFFFF) << 16
			seed = (seed * 125 + 3) % 0x2AAAAB
			table[i + j * 0x100] = high | (seed & 0xFFFF)
	return table


CRYPT = crypt_table()


def name_hash(name, kind):
	a, b = 0x7FED7FED, 0xEEEEEEEE
	for char in name.upper().replace("/", "\\").encode("latin1"):
		a = CRYPT[(kind << 8) + char] ^ ((a + b) & 0xFFFFFFFF)
		b = (char + a + b + (b << 5) + 3) & 0xFFFFFFFF
	return a


def decrypt(data, key):
	words = len(data) // 4
	seed = 0xEEEEEEEE
	out = []
	for value in struct.unpack_from("<%dI" % words, data):
		seed = (seed + CRYPT[0x400 + (key & 0xFF)]) & 0xFFFFFFFF
		value ^= (key + seed) & 0xFFFFFFFF
		key = (((~key << 21) + 0x11111111) & 0xFFFFFFFF) | (key >> 11)
		seed = (value + seed + (seed << 5) + 3) & 0xFFFFFFFF
		out.append(value)
	return struct.pack("<%dI" % words, *out) + data[words * 4:]


class Archive:
	def __init__(self, path):
		self.data = open(path, "rb").read()
		magic, _, _, _, shift, hashes, blocks, hash_count, block_count = struct.unpack_from("<4sIIHHIIII", self.data)
		assert magic == b"MPQ\x1a", magic
		self.sector = 512 << shift
		table = decrypt(self.data[hashes:hashes + hash_count * 16], name_hash("(hash table)", 3))
		self.hashes = [struct.unpack_from("<IIHHI", table, i * 16) for i in range(hash_count)]
		table = decrypt(self.data[blocks:blocks + block_count * 16], name_hash("(block table)", 3))
		self.blocks = [struct.unpack_from("<IIII", table, i * 16) for i in range(block_count)]
		self.by_hash = {(h[0], h[1]): h[4] for h in self.hashes if h[4] < block_count}

	def find(self, name):
		return self.by_hash.get((name_hash(name, 1), name_hash(name, 2)))

	def read(self, name):
		offset, packed, size, flags = self.blocks[self.find(name)]
		assert flags & FLAG_EXISTS and not flags & FLAG_SINGLE
		raw = self.data[offset:offset + packed]
		key = 0
		if flags & FLAG_ENCRYPTED:
			key = name_hash(name.replace("/", "\\").split("\\")[-1], 3)
			if flags & FLAG_FIX_KEY:
				key = ((key + offset) & 0xFFFFFFFF) ^ size
		count = (size + self.sector - 1) // self.sector
		if flags & (FLAG_IMPLODE | FLAG_COMPRESS):
			table = raw[:(count + 1) * 4]
			if key:
				table = decrypt(table, (key - 1) & 0xFFFFFFFF)
			offsets = struct.unpack("<%dI" % (count + 1), table)
		else:
			offsets = [min(i * self.sector, size) for i in range(count + 1)]
		out = []
		for i in range(count):
			part = raw[offsets[i]:offsets[i + 1]]
			if key:
				part = decrypt(part, (key + i) & 0xFFFFFFFF)
			want = min(self.sector, size - i * self.sector)
			if len(part) < want:
				if flags & FLAG_COMPRESS:
					method, part = part[0], part[1:]
					assert method in (2, 8), (name, method)
					part = zlib.decompress(part) if method == 2 else explode(part)
				else:
					part = explode(part)
			assert len(part) == want, (name, i, len(part), want)
			out.append(part)
		return b"".join(out)


def candidate_names(tree):
	names = set()
	stems = set()
	for folder, _, files in os.walk(tree):
		if "3rdParty" in folder or ".git" in folder:
			continue
		for file in files:
			if not file.endswith((".cpp", ".h", ".hpp", ".tsv", ".lua")):
				continue
			text = open(os.path.join(folder, file), encoding="utf8", errors="replace").read()
			for found in re.findall(r"[A-Za-z0-9_\-]+(?:\\{1,2}[A-Za-z0-9_\-\.%' ]+)+", text):
				stems.add(found.replace("\\\\", "\\"))
			if file == "monstdat.tsv":
				rows = [line.split("\t") for line in text.splitlines()]
				columns = [rows[0].index(name) for name in ("assetsSuffix", "trnFile") if name in rows[0]]
				for row in rows[1:]:
					for cell in ([row[column] for column in columns if column < len(row)] if columns else row):
						if "\\" in cell or "/" in cell:
							stems.add("monsters\\" + cell.replace("/", "\\"))
	# The spells' and the objects' art: one file, or one for each direction.
	for table, folder, column, extension in (("missiles/missile_sprites.tsv", "missiles", "name", ".cl2"), ("objects/objdat.tsv", "objects", "file", ".cel")):
		rows = [line.split("\t") for line in open(os.path.join(tree, "assets/txtdata", table), encoding="utf8").read().splitlines()]
		at = rows[0].index(column)
		for row in rows[1:]:
			for number in ("", *range(1, 17)):
				names.add("%s\\%s%s%s" % (folder, row[at], number, extension))
	# The items as they fall and lie on the floor.
	text = open(os.path.join(tree, "Source/items.cpp"), encoding="utf8").read()
	for name in re.findall(r'"([^"]+)"', text[text.index("ItemDropNames[] = {"):].split("};")[0]):
		names.add("items\\%s.cel" % name)
	for stem in stems:
		names.add(stem)
		for extension in (".cel", ".cl2", ".min", ".til", ".sol", ".pal", ".trn", ".dun", ".wav", ".pcx", ".smk", ".amp"):
			names.add(stem + extension)
			names.add(re.sub(r"\.[A-Za-z0-9]+$", "", stem) + extension)
		for letter in "nwahds":
			names.add(stem + letter + ".cl2")
	classes = {"w": "warrior", "r": "rogue", "s": "sorceror", "m": "monk"}
	for char, folder in classes.items():
		for armour in "lmh":
			for weapon in "nusdbamht":
				prefix = char + armour + weapon
				for action in ("as", "aw", "at", "ht", "lm", "fm", "qm", "dt", "bl", "st", "wl"):
					names.add("plrgfx\\%s\\%s\\%s%s.cl2" % (folder, prefix, prefix, action))
	for level in "1234":
		for part in (".cel", ".min", ".til", ".sol", ".amp", "s.cel", ".pal"):
			names.add("levels\\l%sdata\\l%s%s" % (level, level, part))
		for variant in range(1, 6):
			names.add("levels\\l%sdata\\l%s_%d.pal" % (level, level, variant))
	return names


def files_write(archive, names, folder, threads=12):
	"""The files by these names, in the folder; how many bytes."""
	def one(name):
		data = archive.read(name)
		path = os.path.join(folder, *name.split("\\"))
		os.makedirs(os.path.dirname(path), exist_ok=True)
		with open(path, "wb") as out:
			out.write(data)
		return len(data)

	with ThreadPoolExecutor(threads) as pool:
		return sum(pool.map(one, names))


def names_read():
	with open(NAMES, encoding="utf-8") as file:
		return [line.strip() for line in file if line.strip() and not line.startswith("#")]


def main():
	listing = sys.argv[1] == "--names"
	if listing:
		del sys.argv[1]
	archive = Archive(sys.argv[1])
	names = sorted({n.lower() for n in candidate_names(sys.argv[2])})
	found = [n for n in names if archive.find(n) is not None]
	real = sum(1 for b in archive.blocks if b[3] & FLAG_EXISTS and b[2])
	print("names tried %d, found %d of %d files" % (len(names), len(found), real), flush=True)
	wanted = [n for n in found if not n.endswith((".wav", ".smk"))]
	if listing:
		with open(NAMES, "w", encoding="utf-8", newline="\n") as out:
			out.write("# The names of the shareware's files, but the sounds and the videos (tools/mpq.py --names writes it).\n" + "".join(name + "\n" for name in wanted))
		return
	start = time.time()
	total = files_write(archive, wanted, sys.argv[3])
	print("written %d files, %d bytes, %.1f s" % (len(wanted), total, time.time() - start))
	sounds = [archive.blocks[archive.find(n)][2] for n in found if n.endswith(".wav")]
	print("sounds: %d files, %d bytes" % (len(sounds), sum(sounds)))


if __name__ == "__main__":
	main()
