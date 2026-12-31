# Name:         packstill.py
# Description:  Makes the still pictures that game/still.c shows, in data/disc: py -3.14t -I tools/packstill.py, from the project's
#               folder (PIL). SPLASH.BIN is the ChevimanPorts splash (art/chevimanports.bmp); the rest are NOTICES, in the menu's own
#               letters over the original's town (menu.pcx): no 4 MB cartridge, and what may be wrong with the saved game. Each is
#               read back and left in out/still/ as a PNG.
# Version:      0.1.1
# Created:      27-12-2026
# Modified:     31-12-2026 (0.1.1: its folders are tools/folders.py's, for make_disc.py)
# Author:       Sebastian Toyos
#
# The file, big-endian:
#   header       HEADER below: its place on the screen, its size, the rows of a band and how many bands there are
#   colours      256, RGB555 as colour RAM mode 1 takes them; the first is never used: the VDP2 shows what is behind it
#   bands        BLOCK entries of tools/packtitle.py: place in the file, packed size, size
#   the bands    LZ4 blocks, each by itself: one at a time fits in work RAM, which is all there is without the cartridge
import os
import struct
import sys
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image
import folders
from packtitle import BLOCK, SCREEN_HEIGHT, SCREEN_WIDTH, Colours, font, line, lz4, pcx, rgb555, translation, unlz4

HEADER = struct.Struct(">4s6H")
BAND_ROWS = 32
BAND_MOST = SCREEN_WIDTH * BAND_ROWS
FILE_MOST = 160 * 1024	# game/still.c reads it whole to the heap, 210 KB at the start

MENU_FROM = 0		# menu.pcx's first row that is seen
LOGO_BOX = (112, 0, 528, 140)	# where its logo is painted
BARN = 508			# where the barn's black begins, at the logo's right
FIRE_FRAMES, FIRE_TOP = 15, 0
FIRE_MOST = 256 * 1024	# without the cartridge it is in the heap

# A notice: two large lines, below them the small ones, and the last by itself when the game can go on. The words are the other ports'.
# Each is there twice, by the file's ending: English and Spanish.
GO_ON, SIGUE = "PRESS A TO CONTINUE", "PRESIONA A PARA CONTINUAR"
NOTICES = {
	"NOCART.EN": (("THE 4 MB RAM CARTRIDGE", "IS NEEDED"), ("TURN THE CONSOLE OFF", "PUT THE CARTRIDGE IN ITS SLOT", "AND TURN IT ON AGAIN"), None),
	"NOROOM.EN": (("NO ROOM FOR", "THE SAVED GAME"),
	    ("THE BACKUP MEMORY IS FULL", "ERASE A FILE IN THE MEMORY MANAGER", "OR PLAY WITHOUT SAVING"), GO_ON),
	"NOFORMAT.EN": (("THE GAME", "CAN NOT BE SAVED"), ("THE BACKUP MEMORY IS NOT FORMATTED", "YOU CAN PLAY WITHOUT SAVING"), GO_ON),
	"NOSAVE.EN": (("THE GAME", "CAN NOT BE SAVED"), ("THE BACKUP MEMORY GAVE AN ERROR", "YOU CAN PLAY WITHOUT SAVING"), GO_ON),
	"NOREAD.EN": (("THE SAVED GAME", "CAN NOT BE READ"), ("A NEW GAME WILL TAKE ITS PLACE",), GO_ON),
	"NOCART.ES": (("SE NECESITA EL", "CARTUCHO RAM DE 4 MB"), ("APAGA LA CONSOLA", "PON EL CARTUCHO EN SU RANURA", "Y ENCIÉNDELA OTRA VEZ"), None),
	"NOROOM.ES": (("NO HAY LUGAR PARA", "LA PARTIDA GUARDADA"),
	    ("LA MEMORIA ESTÁ LLENA", "BORRA UN ARCHIVO DE LA MEMORIA", "O JUEGA SIN GUARDAR"), SIGUE),
	"NOFORMAT.ES": (("LA PARTIDA NO", "SE PUEDE GUARDAR"), ("LA MEMORIA NO TIENE FORMATO", "PUEDES JUGAR SIN GUARDAR"), SIGUE),
	"NOSAVE.ES": (("LA PARTIDA NO", "SE PUEDE GUARDAR"), ("LA MEMORIA DIO UN ERROR", "PUEDES JUGAR SIN GUARDAR"), SIGUE),
	"NOREAD.ES": (("LA PARTIDA GUARDADA", "NO SE PUEDE LEER"), ("UNA PARTIDA NUEVA TOMARÁ SU LUGAR",), SIGUE),
}
# Font, colour, the dots between letters, the rows' centres.
LARGE = ("42-00", "buttonface", 3, (226, 268))
SMALL = ("24-00", "white", 1, (322, 350, 378))
LAST = ("24-00", "buttonface", 1, 414)
# The menus' own gold and silver are too dark for a television at a distance: these are the game's, by the town's palette.
LETTERS_PALETTE = "levels/towndata/town.pal"
SHADOW = 2		# dots right and down, black, so that the letters are read over the picture


def town():
	"""menu.pcx without the logo that is painted on it, for the one that burns: each of its dots gets the mean of the
	sky's nearest ones, coarser the deeper it is, and the sky's grain, taken from beside."""
	width, height, dots, colours = pcx("menu")
	image = Image.new("RGB", (width, height))
	image.putdata([colours[dot] for dot in dots])
	left, top, right, bottom = LOGO_BOX
	box = [[image.getpixel((x, y)) for x in range(left, right)] for y in range(top, bottom)]
	rows, columns = len(box), len(box[0])
	def near(marks, away):
		"""The marks grown by `away` dots to every side."""
		wide = [[any(row[max(0, x - away):x + away + 1]) for x in range(columns)] for row in marks]
		return [[any(wide[v][x] for v in range(max(0, y - away), min(rows, y + away + 1))) for x in range(columns)] for y in range(rows)]
	# The fire is the only thing with colour, and the letters are black with a light edge: the black that isn't by one is the barn's.
	light = [[red - blue > 22 or max(red, green, blue) > 125 for red, green, blue in row] for row in box]
	by = near(light, 14)
	logo = near([[light[y][x] or (by[y][x] and max(box[y][x]) < 20 and x < BARN - left) for x in range(columns)] for y in range(rows)], 4)
	edge = [[not mark for mark in row] for row in logo]
	levels = [[[(*box[y][x], 1) if edge[y][x] else (0, 0, 0, 0) for x in range(columns)] for y in range(rows)]]
	while len(levels[-1]) > 1 or len(levels[-1][0]) > 1:
		fine = levels[-1]
		levels.append([[tuple(sum(fine[v][u][k] for v in range(y, min(y + 2, len(fine))) for u in range(x, min(x + 2, len(fine[0])))) for k in range(4))
		    for x in range(0, len(fine[0]), 2)] for y in range(0, len(fine), 2)])
	filled = [[tuple(v / max(1, cell[3]) for v in cell[:3]) for cell in row] for row in levels[-1]]
	for fine in reversed(levels[:-1]):
		coarse = filled
		def between(y, x):
			v, u = max(0, (y - 0.5) / 2), max(0, (x - 0.5) / 2)
			v0, u0 = min(int(v), len(coarse) - 1), min(int(u), len(coarse[0]) - 1)
			v1, u1 = min(v0 + 1, len(coarse) - 1), min(u0 + 1, len(coarse[0]) - 1)
			b, a = min(1, v - v0), min(1, u - u0)
			return tuple((coarse[v0][u0][k] * (1 - a) + coarse[v0][u1][k] * a) * (1 - b) + (coarse[v1][u0][k] * (1 - a) + coarse[v1][u1][k] * a) * b
			    for k in range(3))
		filled = [[tuple(v / cell[3] for v in cell[:3]) if cell[3] else between(y, x) for x, cell in enumerate(row)] for y, row in enumerate(fine)]
	for y in range(rows):
		for x in range(columns):
			if not edge[y][x]:
				# The grain: what a dot of the clear sky at the left differs from its neighbours' mean.
				u, v = 4 + (x * 7 + y * 3) % (left - 12), 4 + y % 100
				about = [sum(image.getpixel((u + i, v + j))) / 3 for i in (-2, 0, 2) for j in (-2, 0, 2)]
				grain = max(-6, min(6, about[4] - sum(about) / 9))
				image.putpixel((left + x, top + y), tuple(max(0, min(255, round(value + grain))) for value in filled[y][x]))
	return image


def fire():
	"""FIRE.BIN: the menus' small logo, all its frames, a VDP1 character each."""
	width, height, dots, colours = pcx("smlogo")
	assert height % FIRE_FRAMES == 0
	rows = height // FIRE_FRAMES
	clear, own = dots[0], Colours()
	wide = (width + 7) & ~7
	table = {dot: 0 if dot == clear else own.place(colours[dot]) for dot in sorted(set(dots))}
	frames = [b"".join(bytes(table[dot] for dot in dots[(f * rows + y) * width:(f * rows + y + 1) * width]) + bytes(wide - width)
	    for y in range(rows)) for f in range(FIRE_FRAMES)]
	with ThreadPoolExecutor(FIRE_FRAMES) as pool:
		packed = list(pool.map(lz4, frames))
	out = HEADER.pack(b"FIR1", (SCREEN_WIDTH - width) // 2, FIRE_TOP, wide, rows, rows, FIRE_FRAMES)
	out += struct.pack(">256H", *(own.list + [0x8000] * (256 - len(own.list))))
	at = len(out) + FIRE_FRAMES * BLOCK.size
	body = bytearray()
	for one, data in zip(packed, frames):
		assert unlz4(one, len(data)) == data
		out += BLOCK.pack(at + len(body), len(one), len(data))
		body += one + bytes(-len(one) % 4)
	out += body
	assert len(out) <= FIRE_MOST, len(out)
	folders.disc_write("FIRE.BIN", out)
	print("FIRE.BIN: %d bytes, %d frames of %d x %d, %d colours" % (len(out), FIRE_FRAMES, wide, rows, len(own.list)))
	return frames, own.list, wide, rows


def notice(back, large, small, last):
	_, _, _, colours = pcx("menu")
	image = back
	with open(folders.spawn(LETTERS_PALETTE), "rb") as f:
		raw = f.read(768)
	bright = [tuple(raw[i:i + 3]) for i in range(0, 768, 3)]
	image = image.crop((0, MENU_FROM, SCREEN_WIDTH, MENU_FROM + SCREEN_HEIGHT))
	lines = [(text, *LARGE[:3], middle) for text, middle in zip(large, LARGE[3])]
	lines += [(text, *SMALL[:3], middle) for text, middle in zip(small, SMALL[3])]
	lines += [(last, *LAST)] if last else []
	for text, letters, colour, spacing, middle in lines:
		rows = line(text, font(letters), translation(colour), bright, spacing)
		left, top = (SCREEN_WIDTH - len(rows[0])) // 2, middle - len(rows) // 2
		assert left >= 16, "%s: %d dots wide" % (text, len(rows[0]))
		for away in (SHADOW, 0):
			for y, row in enumerate(rows):
				for x, dot in enumerate(row):
					if dot is not None:
						image.putpixel((left + x + away, top + y + away), dot if away == 0 else (0, 0, 0))
	return image


def splash():
	# At its own size: 640 x 448 has twice the dots of the other ports' screens, which show it at half.
	return Image.open(folders.own("art/chevimanports.bmp")).convert("RGB")


def indexed(image):
	"""The dots, 1 to 255, and the 256 colours as the Saturn has them."""
	dots = list(image.get_flattened_data())
	values = [rgb555(dot) for dot in dots]
	there = sorted(set(values))
	if len(there) <= 255:
		places = {value: 1 + i for i, value in enumerate(there)}
		return bytes(places[value] for value in values), [0x8000] + there + [0x8000] * (255 - len(there)), len(there)
	small = image.quantize(255, method=Image.Quantize.MEDIANCUT, kmeans=4, dither=Image.Dither.NONE)
	raw = small.getpalette()[:255 * 3]
	colours = [rgb555(raw[i:i + 3]) for i in range(0, len(raw), 3)]
	return bytes(1 + dot for dot in small.tobytes()), [0x8000] + colours + [0x8000] * (255 - len(colours)), len(there)


def build(name, image):
	width, height = image.size
	assert width % 8 == 0 and width <= SCREEN_WIDTH and height <= SCREEN_HEIGHT
	dots, colours, there = indexed(image)
	bands = [dots[at:at + width * BAND_ROWS] for at in range(0, len(dots), width * BAND_ROWS)]
	with ThreadPoolExecutor(14) as pool:
		packed = list(pool.map(lz4, bands))
	out = HEADER.pack(b"STL1", (SCREEN_WIDTH - width) // 2 & ~3, (SCREEN_HEIGHT - height) // 2, width, height, BAND_ROWS, len(bands))
	out += struct.pack(">256H", *colours)
	at = len(out) + len(bands) * BLOCK.size
	body = bytearray()
	for one, data in zip(packed, bands):
		out += BLOCK.pack(at + len(body), len(one), len(data))
		body += one + bytes(-len(one) % 4)
	out += body
	assert len(out) <= FILE_MOST, "%s: %d bytes" % (name, len(out))
	folders.disc_write(name, out)
	show(name)
	print("%s: %d bytes, %d x %d, %d colours of %d" % (name, len(out), width, height, min(there, 255), there))


def show(name):
	"""The file back into a picture, by its own places alone."""
	with open(folders.disc(name), "rb") as f:
		data = f.read()
	magic, left, top, width, height, rows, count = HEADER.unpack_from(data)
	colours = struct.unpack_from(">256H", data, HEADER.size)
	dots = bytearray()
	for i in range(count):
		place, packed, size = BLOCK.unpack_from(data, HEADER.size + 512 + i * BLOCK.size)
		dots += unlz4(data[place:place + packed], size)
	assert magic == b"STL1" and len(dots) == width * height and 0 not in dots
	if folders.LOOK is None:
		return
	image = Image.new("RGB", (width, height))
	image.putdata([tuple((colours[dot] >> shift & 31) << 3 for shift in (0, 5, 10)) for dot in dots])
	whole = Image.new("RGB", (SCREEN_WIDTH, SCREEN_HEIGHT))
	whole.paste(image, (left, top))
	os.makedirs(os.path.join(folders.LOOK, "still"), exist_ok=True)
	whole.save(os.path.join(folders.LOOK, "still", "%s.png" % name.replace(".BIN", "")))


def notices_write():
	"""The notices and the fire, which are made of the player's files."""
	back = town()
	for name, texts in NOTICES.items():
		build(name, notice(back, *texts))
	frames, own, wide, rows = fire()
	if folders.LOOK is None:
		return
	back.save(os.path.join(folders.LOOK, "still/town.png"))
	whole = Image.open(os.path.join(folders.LOOK, "still/NOCART.EN.png"))
	for i, dot in enumerate(frames[7]):
		if dot != 0:
			whole.putpixel(((SCREEN_WIDTH - wide) // 2 + i % wide, FIRE_TOP + i // wide), tuple((own[dot] >> shift & 31) << 3 for shift in (0, 5, 10)))
	whole.save(os.path.join(folders.LOOK, "still/NOCART-fire.png"))


if __name__ == "__main__":
	build("SPLASH.BIN", splash())
	notices_write()
