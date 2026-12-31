# Name:         folders.py
# Description:  Where the packers (tools/pack*.py) read and write: the project's own folders, until make_disc.py says others.
# Version:      0.1.0
# Created:      31-12-2026
# Author:       Sebastian Toyos
import os

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UPSTREAM = os.path.join(ROOT, "upstream/devilutionx")
MPQ = os.path.join(ROOT, "data/spawn.mpq")
SPAWN = os.path.join(ROOT, "data/spawn")	# what tools/mpq.py takes out of it
DISC = os.path.join(ROOT, "data/disc")
LOOK = os.path.join(ROOT, "out")		# the packers' pictures to look at; None for none


def tell(packer, now, of):
	"""How far a long packer is: make_disc.py puts its own in this one's place."""


def own(path):
	return os.path.join(ROOT, path)


def upstream(path):
	return os.path.join(UPSTREAM, path)


def spawn(path):
	return os.path.join(SPAWN, path)


def disc(path):
	return os.path.join(DISC, path)


def disc_write(path, data):
	path = disc(path)
	os.makedirs(os.path.dirname(path), exist_ok=True)
	with open(path, "wb") as file:
		file.write(data)
