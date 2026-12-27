# Name:         patching.py
# Description:  What make_fast.py and make_play.py share: a file of DevilutionX's as text, a change that must fit in one place, and the
#               changed files with their patch.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
import difflib
import os

SOURCE = "upstream/devilutionx/Source/"

def text_get(name):
	with open(name, encoding="utf-8", newline="") as f:
		return f.read().replace("\r\n", "\n")

def once(text, old, new):
	if text.count(old) != 1:
		raise SystemExit("%d times in the file: %s" % (text.count(old), old[:60]))
	return text.replace(old, new)

def files_write(folder, patch_name, files):
	"""A file that comes out as it was isn't written: its date is what the builds go by."""
	patch = []
	for name, new in files:
		path = folder + "/" + name
		os.makedirs(os.path.dirname(path), exist_ok=True)
		if not os.path.exists(path) or text_get(path) != new:
			with open(path, "w", encoding="utf-8", newline="\n") as f:
				f.write(new)
		patch += difflib.unified_diff(text_get(SOURCE + name).splitlines(True), new.splitlines(True), "a/Source/" + name, "b/Source/" + name)
	os.makedirs("patches", exist_ok=True)
	with open("patches/" + patch_name, "w", encoding="utf-8", newline="\n") as f:
		f.writelines(patch)
	print("%s/, %d files, %d lines of patch" % (folder, len(files), len(patch)))
