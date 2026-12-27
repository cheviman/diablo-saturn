"""
	Name:         stubs.py
	Description:  Makes logic/stubs.cpp: what the logic's link still lacks. A function says its name and stops the program, so that
	              nothing the game needs goes missing in silence; data is zeros.
	              Usage: py -3.14t stubs.py <linker's output> <out file>, once for each link; it adds to what the file has.
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import os
import re
import sys

# What the machine gives: Janus, or the PC's library.
MACHINE = {"malloc", "free", "calloc", "realloc", "_exit", "read", "gettimeofday", "getentropy", "platform_say", "platform_time_us",
	"platform_time_start", "platform_heap", "platform_stop", "platform_data", "logic_run", "write", "close", "lseek", "fstat", "isatty", "kill", "getpid", "sbrk", "open"}
DATA = {"AutoMapShowItems", "ArtCursor", "provider", "ConnectionNames", "gSaveNumber"}
# Called on the way and right to do nothing: there is no screen.
QUIET = {"ClearCursor", "UnloadFonts", "DeactivateVirtualGamepad", "FreeVirtualGamepadGFX"}

known = set(re.findall(r'^STUB\w*\((\w+)', open(sys.argv[2]).read(), re.M)) if os.path.exists(sys.argv[2]) else set()
found = set(re.findall(r"undefined reference to [`'](\w+)'", open(sys.argv[1]).read())) - MACHINE
if "--sh" in sys.argv:
	found = {n[1:] for n in re.findall(r"undefined reference to [`'](\w+)'", open(sys.argv[1]).read())} - MACHINE
names = sorted(known | found)
plain = lambda n: (re.search(r"\d+([A-Za-z_]\w*?)(?:E|B5cxx11|$)", n[len("_ZN10devilution"):] if n.startswith("_ZN10devilution") else n) or [n, n])[1]
with open(sys.argv[2], "w", encoding="utf8", newline="\n") as out:
	out.write('/**\n *    Name:         stubs.cpp\n *    Description:  Made by tools/stubs.py: what the logic\'s link lacks.\n */\n#include "platform.h"\n\n'
		'#define NAME_(p, n) #p #n\n#define NAME(p, n) NAME_(p, n)\n'
		'#define STUB(n) extern "C" void stub_##n() asm(NAME(__USER_LABEL_PREFIX__, n)); void stub_##n() { platform_say("missing: " #n "\\n"); platform_stop(); }\n'
		'#define STUB_QUIET(n) extern "C" void stub_##n() asm(NAME(__USER_LABEL_PREFIX__, n)); void stub_##n() {}\n'
		'#define STUB_DATA(n) extern "C" char stub_##n[256] asm(NAME(__USER_LABEL_PREFIX__, n)); alignas(16) char stub_##n[256];\n\n')
	for name in names:
		short = plain(name)
		kind = "_DATA" if any(name.endswith("%d%sE" % (len(d), d)) for d in DATA) else "_QUIET" if any("%d%s" % (len(q), q) in name for q in QUIET) else ""
		out.write("STUB%s(%s)\n" % (kind, name))
print(len(names), "names")
