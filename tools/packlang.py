# Name:         packlang.py
# Description:  Makes data/disc/SPANISH.BIN, the texts logic/language.cpp gives in place of the English ones: py -3.14t tools/packlang.py,
#               from the project's folder. They are DevilutionX's own translation (Translations/es.po, by its translators), only what this
#               game can show, and OWN, the words that are this port's. It says which texts of the sources have no translation.
# Version:      0.1.1
# Created:      27-12-2026
# Modified:     31-12-2026 (0.1.1: from any folder)
# Author:       Sebastian Toyos
#
# The file stays in low work RAM for the whole game, so the speeches, two thirds of it, are packed. Big-endian:
#   header       HEADER below: "LNG1", how many texts, speeches and pieces, and the largest piece's size
#   pieces       where each one begins, and the last one's end
#   hashes       of the English texts, in order: FNV-1a's, of 32 bits; no two texts here share one, and that is checked
#   texts        by hash: the place of the Spanish one after `short`, or SPEECH and a speech's number
#   speeches     piece and place in it
#   short        its size is a multiple of 4; UTF-8, each ends in 0
#   the pieces   deflate, several speeches each: PIECE bytes unpacked at the most
import csv
import os
import re
import struct
import zlib

import folders

ROOT = folders.upstream("")
OUT = folders.disc("SPANISH.BIN")
# es.po names the sources of its day: control.cpp is a folder now. The rest is of the files the game is built of.
MORE = {"Source/control.cpp", "Source/gmenu.cpp"}
# They are in the build, but nothing of this game shows them: the menus' settings and the keyboard's help.
WITHOUT = {"Source/options.cpp", "Source/help.cpp"}
# What of the build has texts that this game never shows, so that they needn't be told of: the network's, the mouse's shop.
UNSEEN = {"Source/control/control_chat_commands.cpp", "Source/qol/visual_store.cpp", "Source/translation_dummy.cpp"}
# textdat.tsv's rows from this one on are Hellfire's words.
HELLFIRE = "TEXT_GRAVE1"
FONT = set(map(chr, range(32, 127))) | set("áéíóúüñÁÉÍÓÚÜÑ¿¡ä©\n")

# This port's words, and the original's where its translation doesn't fit here.
OWN = {
	# One sentence in four lines (stores.cpp), which es.po has word by word.
	"Talking to {:s}": "Hablar con {:s}",
	"is not available": "no es posible",
	"in the shareware": "en la versión",
	"version": "shareware",
	"Language": "Idioma", "Options": "Opciones", "Music volume": "Volumen de la música", "Effects volume": "Volumen de los efectos",
	"Controls": "Controles", "Original controls": "Controles originales", "Back": "Volver", "Continue": "Continuar", "Pause": "Pausa",
	"Attack, talk": "Atacar, hablar", "Use, pick up": "Usar, recoger", "Cast spell": "Lanzar hechizo", "Healing potion": "Poción de vida",
	"Mana potion": "Poción de maná", "Stand ground": "Atacar quieto",
	"Find the target by itself": "Buscar el blanco solo", "Pick up gold by itself": "Recoger el oro solo", "Refill the belt": "Rellenar el cinturón", "Yes": "Sí", "No": "No",
	"Game saved": "Partida guardada", "Not saved: the memory is full": "Sin guardar: la memoria está llena",
	"Not saved: the memory is not formatted": "Sin guardar: la memoria no tiene formato",
	"Not saved: the memory gave an error": "Sin guardar: la memoria dio un error",
	"The options could not be kept": "No se guardaron las opciones",
	"Other spell": "Otro hechizo",
	"Inventory": "Inventario", "Character": "Personaje", "Spells": "Hechizos", "Quests": "Misiones", "Map": "Mapa",
	"%c: take  %c: use  %c: close": "%c: tomar  %c: usar  %c: cerrar", "%c: ready  %c: close": "%c: preparar  %c: cerrar",
	"%c: add  %c: inventory  %c: close": "%c: sumar  %c: inventario  %c: cerrar", "%c: inventory  %c: close": "%c: inventario  %c: cerrar", "%c: read  %c: close": "%c: leer  %c: cerrar", "%c: close": "%c: cerrar",
	"%c + START: over the game  %c: close": "%c + START: sobre el juego  %c: cerrar",
	"Press START to restart in town.": "Presiona START para volver al pueblo.", "Hero": "Héroe",
	"fires quick arrows": "dispara flechas rápidas", "fires fast arrows": "dispara flechas veloces",
}


HEADER = struct.Struct(">4s4H")
SPEECH = 0x8000
PIECE = 8192


def plain(text):
	return re.sub(r"\\(.)", lambda m: {"n": "\n", "t": "\t"}.get(m[1], m[1]), text)


def po(path):
	"""The entries: (sources, {msgid, msgctxt, msgstr, msgstr[0]...})."""
	with open(path, encoding="utf-8") as f:
		blocks = f.read().split("\n\n")
	for block in blocks:
		fields, key = {}, None
		for line in block.split("\n"):
			found = re.match(r'(msgctxt|msgid_plural|msgid|msgstr(?:\[\d\])?) "(.*)"$', line)
			if found:
				key = found[1]
				fields[key] = found[2]
			elif line.startswith('"') and key:
				fields[key] += line[1:-1]
		if fields.get("msgid"):
			refs = " ".join(re.findall(r"^#: (.*)$", block, re.M)).split()
			yield {ref.rsplit(":", 1)[0] for ref in refs}, {k: plain(v) for k, v in fields.items()}


def built():
	names = set()
	for path in ("logic/some.txt", "logic/ui-sources.txt"):
		with open(folders.own(path)) as f:
			names |= {"Source/" + line.strip() for line in f if line.strip() and not line.startswith("#")}
	return names


def speeches():
	"""textdat.tsv's texts in its order: the game's own, and Hellfire's."""
	with open(ROOT + "assets/txtdata/text/textdat.tsv", encoding="utf-8", newline="") as f:
		rows = [line.rstrip("\r\n").split("\t") for line in f][1:]
	cut = [row[0] for row in rows].index(HELLFIRE)
	own = list(dict.fromkeys(plain(row[1]) for row in rows[:cut] if row[1]))
	return own, {plain(row[1]) for row in rows[cut:]} - set(own)


def shown():
	"""The texts of the shareware's data: every cell of the tables, and the ones that the original's code asks for by it."""
	cells = set()
	for folder, _, files in os.walk(ROOT + "assets/txtdata"):
		for name in files:
			if name.endswith(".tsv") and "unused" not in name:
				with open(os.path.join(folder, name), encoding="utf-8") as f:
					cells |= {plain(cell) for line in f for cell in line.rstrip("\r\n").split("\t")}
	return cells


def spec(text):
	"""What a format takes, by the order of its arguments."""
	out, n = {}, 0
	for index, kind in re.findall(r"\{(\d*)(:[^}]*)?\}", text):
		out[int(index) if index else n] = kind
		n += 0 if index else 1
	return out


def fnv(key):
	value = 2166136261
	for byte in key.encode():
		value = (value ^ byte) * 16777619 & 0xFFFFFFFF
	return value


def main():
	sources, cells = (built() | MORE) - WITHOUT, shown()
	spoken, hellfire = speeches()
	texts = {}
	for refs, entry in po(ROOT + "Translations/es.po"):
		key = entry["msgid"]
		if key in hellfire or not (refs & (sources - {"Source/translation_dummy.cpp"}) or key in cells):
			continue
		if "msgid_plural" in entry:
			# logic/language.cpp's keys: \1 is one's, \2 is many's.
			pairs = [("\1" + key, entry["msgstr[0]"], key), ("\2" + key, entry["msgstr[1]"], entry["msgid_plural"])]
		else:
			pairs = [((entry["msgctxt"] + "\4" if "msgctxt" in entry else "") + key, entry["msgstr"], key)]
		for name, text, english in pairs:
			# An empty one is a name that stays as it is.
			if text and text != english:
				assert spec(text) == spec(english), (english, text)
				# A tab in the middle of a sentence, once: the letters have none.
				texts[name] = text.replace("\t", " ")
	texts.update(OWN)
	for text in texts.values():
		assert set(text) <= FONT, (text, set(text) - FONT)

	known = {entry["msgid"] for _, entry in po(ROOT + "Translations/es.po")} | set(OWN)
	for name in sorted(sources - UNSEEN):
		path = ROOT + name
		if os.path.exists(path):
			with open(path, encoding="utf-8") as f:
				code = re.sub(r"/\*.*?\*/", "", f.read(), flags=re.S)
			for literal in re.findall(r'\b(?:_|N_|ngettext|(?:P_|pgettext)\(\s*"\w+",\s*(?=")|(?:_|N_|ngettext))\(?\s*((?:"(?:[^"\\]|\\.)*"\s*)+)', code):
				key = plain("".join(re.findall(r'"((?:[^"\\]|\\.)*)"', literal)))
				if key not in known:
					print("no Spanish: %s: %r" % (name, key))

	table = sorted((fnv(key), key, text) for key, text in texts.items())
	assert len({value for value, _, _ in table}) == len(table), "two texts share a hash"
	pieces, where = [b""], {}
	for key in spoken:
		if key in texts:
			text = texts[key].encode() + b"\0"
			if len(pieces[-1]) + len(text) > PIECE:
				pieces.append(b"")
			where[key] = (len(where), len(pieces) - 1, len(pieces[-1]))
			pieces[-1] += text
	short, places, refs = bytearray(), {}, []
	for _, key, text in table:
		if key in where:
			refs.append(SPEECH | where[key][0])
			continue
		if text not in places:
			places[text] = len(short)
			short += text.encode() + b"\0"
		refs.append(places[text])
	short += bytes(-len(short) % 4)
	assert len(short) <= SPEECH and not set(where) - set(texts)
	packed = []
	for piece in pieces:
		stream = zlib.compressobj(9, zlib.DEFLATED, -15, 9)
		packed.append(stream.compress(piece) + stream.flush())
	head = struct.pack(">%dI" % len(table), *(value for value, _, _ in table)) + struct.pack(">%dH" % len(refs), *refs)
	head += b"".join(struct.pack(">2H", piece, place) for _, piece, place in where.values())
	at = HEADER.size + 4 * (len(pieces) + 1) + len(head) + len(short)
	ends = [at]
	for one in packed:
		ends.append(ends[-1] + len(one))
	data = HEADER.pack(b"LNG1", len(table), len(where), len(pieces), max(map(len, pieces))) + struct.pack(">%dI" % len(ends), *ends)
	data += head + short + b"".join(packed)
	with open(OUT, "wb") as f:
		f.write(data)
	print("%s: %d texts, %d of them speeches, %d bytes: %d the short ones, %d the speeches" % (OUT, len(table), len(where), len(data), len(short),
	    sum(map(len, packed))))


if __name__ == "__main__":
	main()
