"""
	Name:         lto_make.py
	Description:  A make for the one makefile GCC writes when it links in parallel (-flto=8): targets with one command each. devkitPro's make
	              dies as it starts on this machine now and then (msys-2.0.dll, add_item), and the pieces are then missing with no more said.
	              GCC takes it from the MAKE variable, that tools/disc.sh sets: an .exe that only calls this (out/lto).
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

makefile, jobs = None, 8
arguments = sys.argv[1:]
for i, argument in enumerate(arguments):
	if argument == "-f":
		makefile = arguments[i + 1]
	elif argument.startswith("-j") and argument[2:].isdigit():
		jobs = int(argument[2:])
if makefile is None:	# GCC asks first whether there is one
	print("lto_make")
	sys.exit(0)
commands = []
for line in open(makefile, encoding="utf-8", errors="surrogateescape").read().replace("\\\n", " ").split("\n"):
	if line.startswith("\t"):
		commands.append(line.strip().lstrip("@-+ "))


def words(command):
	# GCC writes the program bare and each argument in single quotes, with nothing escaped inside but the dollar.
	return [(a or b or c).replace("$$", "$") for a, b, c in re.findall(r"'([^']*)'|\"([^\"]*)\"|(\S+)", command)]


def run(command):
	return subprocess.run(words(command)).returncode


# After each piece it empties the piece's input with touch and mv, only to save room on the disk.
commands = [c for c in commands if not c.startswith("touch ")]
with ThreadPoolExecutor(jobs) as pool:
	codes = list(pool.map(run, commands))
print("lto_make: %d pieces" % len(commands))
sys.exit(1 if any(codes) or not commands else 0)
