"""
	Name:         sdlnames.py
	Description:  Writes logic/shim/sdl_names.h: a number for each of SDL 3's constants the sources name.
	              Usage: py -3.14t sdlnames.py <Source folder> <header>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import os
import re
import sys

KINDS = "EVENT|GAMEPAD|SCANCODE|BUTTON|PIXELFORMAT|HAT|BLENDMODE|SCALEMODE|MESSAGEBOX|INIT|WINDOW|MOUSEWHEEL|TEXTUREACCESS|HINT|PROP|SYSTEM_CURSOR"
names = set()
for folder, _, files in os.walk(sys.argv[1]):
	for file in files:
		if file.endswith((".cpp", ".h", ".hpp")):
			text = open(os.path.join(folder, file), encoding="utf8", errors="replace").read()
			names.update(re.findall(r"\b(?:SDL_(?:%s)_\w+|SDLK_\w+|SDL_KMOD_\w+)" % KINDS, text))
# A letter's and a digit's key is its character, as the code does sums with them.
with open(sys.argv[2], "w", encoding="utf8", newline="\n") as out:
	out.write("/**\n *    Name:         sdl_names.h\n *    Description:  Made by tools/sdlnames.py: SDL 3's constants, each a number of its own.\n */\n#pragma once\n\n")
	for i, name in enumerate(sorted(names)):
		key = re.fullmatch(r"SDLK_([A-Za-z0-9])", name)
		value = ord(key.group(1).lower()) if key else 1 << (i % 14) if name.startswith("SDL_KMOD") else 0x1000 + i
		out.write('#define %s %s\n' % (name, '"%s"' % name if name.startswith(("SDL_HINT", "SDL_PROP")) else value))
print(len(names), "names")
