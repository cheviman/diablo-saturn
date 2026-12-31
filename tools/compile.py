"""
	Name:         compile.py
	Description:  Compiles DevilutionX's sources for the SH-2, or with a PC's compiler, as they are, and says what fails.
	              Usage: py -3.14t compile.py <list file> <out folder> [--errors N] [flags...]
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import collections
import os
import re
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# The toolchain comes with Janus, whose folder tools/disc.sh takes the same way.
TOOLS = os.path.join(os.environ.get("JANUS", os.path.join(HERE, "janus")), "bin", "sh2eb-elf-")
SOURCE = os.path.join(HERE, "upstream/devilutionx/Source")
FLAGS = ["-std=gnu++23", "-m2", "-mb", "-Os", "-ffunction-sections", "-fdata-sections", "-fno-rtti", "-fno-exceptions", "-fno-threadsafe-statics",
	"-fno-asynchronous-unwind-tables", "-w", "-DUSE_SDL3", "-DNONET", "-DNOSOUND", "-DUNPACKED_MPQS", "-DUNPACKED_SAVES", "-DDISABLE_DEMOMODE",
	"-DNDEBUG", "-DDVL_EXCEPTIONS=0", "-DDEVILUTIONX_RESAMPLER_SPEEX", "-DDEVILUTIONX_DEFAULT_RESAMPLER=Speex", "-I" + HERE + "/logic", "-include", HERE + "/logic/shim/prelude.h", "-I" + HERE + "/logic/shim", "-I" + SOURCE, "-I" + HERE + "/upstream/devilutionx/3rdParty/tl"]


def main():
	names = [line.split("#")[0].strip() for line in open(sys.argv[1])]
	names = [n for n in names if n]
	out = sys.argv[2]
	os.makedirs(out, exist_ok=True)
	extra = sys.argv[3:]

	def one(name):
		path = os.path.join(HERE, name[1:]) if name.startswith("@") else os.path.join(SOURCE, name)
		target = os.path.join(out, re.sub(r"[/\\@]", "_", name) + ".o")
		done = subprocess.run([TOOLS + "g++", *FLAGS, *extra, "-c", path, "-o", target], capture_output=True, text=True)
		return name, done.returncode, done.stderr

	with ThreadPoolExecutor(8) as pool:
		results = list(pool.map(one, names))
	bad = [r for r in results if r[1]]
	print("%d compiled, %d failed: %s" % (len(results) - len(bad), len(bad), " ".join(r[0] for r in bad)))
	kinds = collections.Counter()
	where = {}
	for name, _, text in bad:
		for line in text.splitlines():
			found = re.search(r"(\S+?):(\d+):\d+: (?:fatal )?error: (.*)", line)
			if found:
				kinds[found.group(3)] += 1
				where.setdefault(found.group(3), "%s:%s" % (os.path.basename(found.group(1)), found.group(2)))
	for text, count in kinds.most_common(45):
		print("%4d %s [%s]" % (count, text[:150], where[text]))


main()
