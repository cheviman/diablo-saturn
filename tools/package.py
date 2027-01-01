"""
	Name:         package.py
	Description:  The player's package: py -3.14t tools/package.py --version <version> --mpq <spawn.mpq> --licences <folder>. Out of build-kit/play.kit (or
	              --kit) and build-maker/bin/Release it writes out/diablo-saturn-<version>-win64.zip, with the Python that runs this, cut to
	              what the disc maker uses. <folder> has the licences that aren't in this repository: COPYING.picolibc, Janus.txt and
	              Janus-libyaul.txt.
	              It makes a disc of spawn.mpq first, with the package's own files and Python, and stops if a piece of that file, of the files in it or of what was made of them is in
	              any file of the package.
	Version:      0.2.0
	Created:      31-12-2026
	Updated:      01-01-2027 (0.2.0: the disc is made by the package itself, so that one that lacks a file isn't written)
	Author:       Sebastian Toyos
"""
import argparse
import glob
import os
import subprocess
import sys
import tempfile
import zipfile
from concurrent.futures import ThreadPoolExecutor

import make_disc
import mpq
import packlogic

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = "diablo-saturn"
DATE = (2026, 12, 31, 0, 0, 0)		# of every file in the zip, so that the same pieces make the same zip
KIT = ["A.BIN", "ABS.TXT", "BIB.TXT", "CPY.TXT", "IP.BIN", "LWRAM.BIN", "SPANISH.BIN", "SPLASH.BIN", "TABLES.BIN"]
TOOLS = ["art.py", "folders.py", "make_disc.py", "maker_texts.py", "mp3.py", "mpq.py", "orbs.py", "packart.py", "packcut.py", "packlogic.py",
	"packsound.py", "packstill.py", "packtitle.py", "packui.py", "padart.py", "spawn_names.txt"]
# DevilutionX's files that the packers read, and no more.
UPSTREAM = ["LICENSE.md", "Source/items.cpp", "Source/panels/spell_icons.cpp", "Source/panels/spell_icons.hpp", "Source/tables/itemdat.h",
	*("assets/data/" + name for name in ("boxleftend.clx", "boxmiddle.clx", "boxrightend.clx", "charbg.clx", "inv/objcurs-widths.txt")),
	*("assets/fonts/" + name for name in ("12-00.clx", "24-00.clx", "30-00.clx", "42-00.clx", "*.trn")), "assets/levels/towndata/*",
	*("assets/txtdata/" + name for name in ("classes/warrior/sprites.tsv", "items/itemdat.tsv", "items/unique_itemdat.tsv",
		"missiles/missile_sprites.tsv", "monsters/monstdat.tsv", "objects/objdat.tsv", "sound/effects.tsv", "towners/*"))]
# Python's own. The rest of its library that has nothing to do here is left out.
LIBRARY_OUT = {"__pycache__", "__phello__", "_pyrepl", "asyncio", "curses", "dbm", "ensurepip", "idlelib", "multiprocessing", "pydoc_data",
	"site-packages", "sqlite3", "test", "turtledemo", "unittest", "venv", "wsgiref", "xmlrpc"}
PYTHON = ["python3.14t.exe", "pythonw3.14t.exe", "python314t.dll", "vcruntime140.dll", "vcruntime140_1.dll"]
MODULES = ["_ctypes", "_queue", "_tkinter", "_bz2", "_lzma", "_zstd", "select", "_socket"]
MODULES_DLLS = ["libffi-8.dll", "libtommath.dll", "tcl90.dll", "tcl9tk90.dll", "zlib1.dll"]
PIL_OUT = ("ImageTk.py", "ImageQt.py", "_tkinter_finder.py")
ROW, HEAD, PLAIN = 64, 8, 8		# the bytes of a row that tell a piece of the data, of its start, and the values that make it one


def read(*path):
	with open(os.path.join(*path), "rb") as file:
		return file.read()


def plain(row):
	"""A row that says nothing of where it's from: few values, or numbers that go one by one, as every program's tables have."""
	return len(set(row)) <= PLAIN or any(len({(b - a) & 0xFF for a, b in zip(row, row[wide:])}) <= 2 for wide in (1, 2, 4))


def rows_make(pieces):
	"""Every row of the pieces: whoever has 127 bytes of a piece has one whole."""
	rows = set()
	for data in pieces:
		rows.update(data[at:at + ROW] for at in range(0, len(data) - ROW + 1, ROW))
	return rows


def rows_in(data, rows, heads):
	"""The rows that are in data, at any place, but the plain ones."""
	return {row for row in {data[at:at + ROW] for at in range(len(data) - ROW + 1) if data[at:at + HEAD] in heads and data[at:at + ROW] in rows}
		if not plain(row)}


def python_files():
	base = sys.base_prefix
	files = {name: read(base, name) for name in PYTHON}
	files.update({"%s.cp314t-win_amd64.pyd" % name: read(base, "DLLs", "%s.cp314t-win_amd64.pyd" % name) for name in MODULES})
	files.update({name: read(base, "DLLs", name) for name in MODULES_DLLS})
	# Only what is here is Python's path: nothing of what the player has installed.
	files["python314t._pth"] = b"python314.zip\r\n.\r\n"
	library, lib = tempfile.TemporaryFile(), os.path.join(base, "Lib")
	with zipfile.ZipFile(library, "w", zipfile.ZIP_STORED) as out:
		for folder, inside, names in os.walk(lib):
			inside[:] = sorted(name for name in inside if name not in LIBRARY_OUT)
			for name in sorted(names):
				if name.endswith(".py"):
					path = os.path.relpath(os.path.join(folder, name), lib).replace(os.sep, "/")
					out.writestr(zipfile.ZipInfo(path + "c", DATE), code(read(folder, name), path))
	library.seek(0)
	files["python314.zip"] = library.read()
	import PIL
	pil = os.path.dirname(PIL.__file__)
	files.update({"PIL/" + name: read(pil, name) for name in os.listdir(pil)
		if name.endswith(".py") and name not in PIL_OUT or name == "_imaging.cp314t-win_amd64.pyd"})
	return files


def code(source, path):
	"""A module compiled, with no path of this computer in it: what a .pyc has (PEP 552, unchecked)."""
	import importlib.util
	import marshal
	return importlib.util.MAGIC_NUMBER + b"\x01\0\0\0" + importlib.util.source_hash(source) + marshal.dumps(compile(source, path, "exec", dont_inherit=True))


def upstream_files():
	"""DevilutionX's, each as its own repository has it."""
	base = os.path.join(ROOT, "upstream", "devilutionx")
	names = sorted({os.path.relpath(path, base).replace(os.sep, "/") for one in UPSTREAM for path in glob.glob(os.path.join(base, one))})
	git = ["git", "-C", base]
	kept = subprocess.run([*git, "ls-tree", "-r", "HEAD", "--", *names], capture_output=True, text=True, check=True).stdout.splitlines()
	here = subprocess.run([*git, "hash-object", "--", *names], capture_output=True, text=True, check=True).stdout.split()
	kept = {line.split("\t")[1]: line.split()[2] for line in kept}
	for name, one in zip(names, here):
		if kept.get(name) != one:
			sys.exit("upstream/devilutionx/%s isn't as DevilutionX has it" % name)
	return {name: read(base, name) for name in names}


def data_all(archive_path, files):
	"""spawn.mpq, the files in it and what the package's disc maker makes of them."""
	with tempfile.TemporaryDirectory() as folder:
		work, package = os.path.join(folder, "work"), os.path.join(folder, "package")
		for name, data in files.items():
			path = os.path.join(package, name)
			os.makedirs(os.path.dirname(path), exist_ok=True)
			with open(path, "wb") as file:
				file.write(data)
		made = subprocess.run([os.path.join(package, "program/python/python3.14t.exe"), os.path.join(package, "program/tools/make_disc.py"),
			os.path.abspath(archive_path), folder, "--work", work], capture_output=True, text=True)
		if made.returncode != 0:
			sys.exit("the package can't make a disc: " + (made.stdout + made.stderr)[-500:])
		archive = mpq.Archive(archive_path)
		names = {name.lower() for name in mpq.candidate_names(os.path.join(ROOT, "upstream", "devilutionx"))}
		# The shareware's sounds are MP3 files; the monsters' have an action's letter and a number.
		sounds = {name[:-4] + ".mp3" for name in names if name.endswith(".wav")} | {"%s%s%d.mp3" % (name[:-5], letter, number)
			for name in names if name.startswith("monsters") and name.endswith(".cl2") for letter in "ahds" for number in (1, 2)}
		pieces = [read(archive_path), *(archive.read(name) for name in sorted(sounds) if archive.find(name) is not None)]
		for made in ("spawn", "disc"):
			pieces += [read(at, name) for at, _, names in os.walk(os.path.join(work, made)) for name in names]
	return pieces


def data_check(files, pieces):
	rows = rows_make(pieces)
	# What DevilutionX gives in its own repository isn't the player's file, though the disc's files have it too. TABLES.BIN is its tables, one
	# after the other: the kit's has to be the one made now, of nothing else.
	with tempfile.TemporaryDirectory() as folder:
		base = os.path.join(ROOT, "upstream", "devilutionx")
		if subprocess.run(["git", "-C", base, "status", "--porcelain", "--", "assets"], capture_output=True, check=True).stdout:
			sys.exit("upstream/devilutionx/assets isn't as DevilutionX has it")
		packlogic.tables_write(base, os.path.join(folder, "TABLES.BIN"))
		tables = read(folder, "TABLES.BIN")
	if tables != files["program/saturn/cd/TABLES.BIN"]:
		sys.exit("the kit's TABLES.BIN isn't DevilutionX's tables")
	heads = {row[:HEAD] for row in rows}
	theirs = [rows_in(data, rows, heads) for name, data in (*files.items(), ("/upstream/devilutionx/", tables)) if "/upstream/devilutionx/" in name]
	rows.difference_update(*theirs)
	heads = {row[:HEAD] for row in rows}
	control = files["program/saturn/cd/A.BIN"][:1001]
	for number, piece in enumerate(pieces):
		middle = next((at for at in range(len(piece) // 2 // ROW * ROW, len(piece) - ROW, ROW) if piece[at:at + ROW] in rows and not plain(piece[at:at + ROW])), None)
		if middle is not None and not rows_in(control + piece[middle:middle + ROW] + control, rows, heads):
			sys.exit("the check doesn't see piece %d of the player's data" % number)
	if not rows_in(files["program/saturn/cd/A.BIN"] + pieces[0][len(pieces[0]) // 2:][:2 * ROW], rows, heads):
		sys.exit("the check doesn't see a piece of spawn.mpq at the end of A.BIN")
	with ThreadPoolExecutor(8) as pool:
		found = dict(zip(files, pool.map(lambda data: rows_in(data, rows, heads), files.values())))
	taken = ["%s: %d rows, the first %s" % (name, len(some), min(some).hex()) for name, some in found.items() if some]
	if taken:
		sys.exit("the player's data is in the package:\n" + "\n".join(taken))
	print("the player's data: %d pieces, %d rows looked for in %d files, none there" % (len(pieces), len(rows), len(files)))


def paths_check(files):
	"""No file says where it was made."""
	home = os.path.expanduser("~")
	for path in (home, ROOT):
		for one in (path, path.replace("\\", "/"), path.replace("\\", "\\\\")):
			for kind in ("utf-8", "utf-16-le"):
				taken = [name for name, data in files.items() if one.encode(kind).lower() in data.lower()]
				if taken:
					sys.exit("a path of this computer is in " + ", ".join(taken))


def main():
	parser = argparse.ArgumentParser()
	parser.add_argument("--version", default="dev")
	parser.add_argument("--mpq", default=os.path.join(ROOT, "data", "spawn.mpq"))
	parser.add_argument("--kit", default=os.path.join(ROOT, "build-kit", "play.kit"))
	parser.add_argument("--credits", default=os.path.join(ROOT, "CREDITS.md"))
	parser.add_argument("--licences", default=os.path.join(ROOT, "out", "licences"))
	args = parser.parse_args()
	if sys.platform != "win32" or sys.version_info[:2] != (3, 14) or sys._is_gil_enabled():
		sys.exit("the package takes the Python that runs this: Windows's 3.14t, with Pillow")
	make_disc.mpq_check(args.mpq)
	tool = os.path.join(ROOT, "build-maker", "bin", "Release")
	if sorted(os.listdir(os.path.join(args.kit, "cd"))) != KIT or os.listdir(os.path.join(args.kit, "audio")):
		sys.exit("the kit has what no kit has")
	files = {"program/saturn/cd/" + name: read(args.kit, "cd", name) for name in KIT}
	files["program/saturn/image.txt"] = read(args.kit, "image.txt")
	files["Diablo Saturn.exe"] = read(tool, "Diablo Saturn.exe")
	files["program/satdisc.dll"] = read(tool, "satdisc.dll")
	files["program/maker/window.py"] = read(ROOT, "maker", "window.py")
	files["program/game/padart.h"] = read(ROOT, "game", "padart.h")
	files.update({"program/tools/" + name: read(ROOT, "tools", name) for name in TOOLS})
	files.update({"program/upstream/devilutionx/" + name: data for name, data in upstream_files().items()})
	files.update({"program/python/" + name: data for name, data in python_files().items()})
	files["README.txt"] = b"\xef\xbb\xbf" + read(ROOT, "maker", "README.txt").replace(b"\r\n", b"\n").replace(b"\n", b"\r\n")
	import importlib.metadata
	pillow = importlib.metadata.distribution("pillow")
	pillow = next(str(path.locate()) for path in pillow.files if path.name == "LICENSE")
	for name, path in (("diablo-saturn and DevilutionX", (ROOT, "LICENSE.md")), ("Janus", (args.licences, "Janus.txt")),
	    ("Janus-libyaul", (args.licences, "Janus-libyaul.txt")), ("picolibc", (args.licences, "COPYING.picolibc")),
	    ("Python, Tcl and Tk", (sys.base_prefix, "LICENSE.txt")), ("Pillow", (pillow,))):
		files["licenses/%s.txt" % name] = read(*path)
	# It says that DevilutionX is modified, which its licence asks for, and LICENSE.md names it.
	files["licenses/CREDITS.md"] = read(args.credits)
	paths_check(files)
	data_check(files, data_all(args.mpq, files))
	path = os.path.join(ROOT, "out", "%s-%s-win64.zip" % (NAME, args.version))
	os.makedirs(os.path.dirname(path), exist_ok=True)
	with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as package:
		for name in sorted(files):
			info = zipfile.ZipInfo(NAME + "/" + name, DATE)
			info.compress_type = zipfile.ZIP_DEFLATED
			package.writestr(info, files[name], compresslevel=9)
	print("%s: %d files, %.1f MB, %.1f MB unzipped" % (os.path.relpath(path, ROOT), len(files), os.path.getsize(path) / 1e6, sum(map(len, files.values())) / 1e6))


if __name__ == "__main__":
	main()
