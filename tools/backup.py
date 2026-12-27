"""
	Name:         backup.py
	Description:  The console's backup memory put in the states that the game has a notice for, for tools/drive.py's m: step. The 32 KB are
	              the odd bytes of 180000 to 18FFFF. Its form is the BIOS's, as the community describes it (SegaXtreme, "backup memory
	              structure", 2010): blocks of 64 bytes, the first with "BackUpRam Format" over and over and the second free; a file's
	              first block has 80000000, the name (11), the language, the comment (10), the date (4), the size (4), and from there on
	              the numbers of its other blocks, up to a 0, and the data; the other blocks have 00000000 and 60 bytes.
	Version:      0.1.0
	Created:      27-12-2026
	Author:       Sebastian Toyos
"""
import struct

SIZE, BLOCK = 0x8000, 64
SIGN = b"BackUpRam Format"
FIRST = 2
HEAD = 34


def files(memory):
	"""name: first block's number."""
	found = {}
	for number in range(FIRST, SIZE // BLOCK):
		at = number * BLOCK
		if memory[at:at + 4] == b"\x80\0\0\0":
			found[memory[at + 4:at + 15].rstrip(b"\0").decode("latin-1")] = number
	return found


def made(memory, what):
	memory = bytearray(memory)
	if memory[:16] != SIGN:
		raise SystemExit("the memory isn't formatted yet: %s" % bytes(memory[:16]))
	if what == "blank":
		return bytes(SIZE)
	if what == "full":
		# One file with every block but 4: DIABLO takes some 28.
		if files(memory):
			raise SystemExit("not empty: %s" % files(memory))
		others = list(range(FIRST + 1, SIZE // BLOCK - 4))
		rest = b"".join(struct.pack(">H", n) for n in others) + b"\0\0"
		size = (len(others) + 1) * (BLOCK - 4) - (HEAD - 4) - len(rest)
		body = b"FILLER\0\0\0\0\0" + b"\1" + b"FULL\0\0\0\0\0\0" + bytes(4) + struct.pack(">I", size) + rest + bytes(size)
		for i, number in enumerate([FIRST] + others):
			memory[number * BLOCK:(number + 1) * BLOCK] = (b"\x80\0\0\0" if i == 0 else bytes(4)) + body[i * 60:(i + 1) * 60].ljust(60, b"\0")
		return bytes(memory)
	if what == "damage":
		# A bit of the hero's, in the file's last block but one.
		at = files(memory)["DIABLO"] * BLOCK + HEAD
		blocks = []
		while (number := struct.unpack_from(">H", memory, at)[0]) != 0:
			blocks.append(number)
			at += 2
			if at % BLOCK == 0:	# the list goes on in the next of its blocks
				at = blocks[0] * BLOCK + 4
		memory[blocks[-2] * BLOCK + 20] ^= 1
		return bytes(memory)
	raise SystemExit("no state: " + what)
