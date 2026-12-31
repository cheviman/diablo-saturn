# Name:         make_disc.py
# Description:  The game's disc, made on the player's computer of their own spawn.mpq: python tools/make_disc.py <spawn.mpq> <folder> leaves
#               <folder>/Diablo with Diablo.cue, Diablo.iso and the audio tracks. Python 3.12 or later, with Pillow; nothing else on Windows,
#               and a C compiler (cc) on another system the first time.
#               More: --kit <folder>, the programs (by default saturn, the package's, or the build's play.kit); --lang en or es;
#               --work <folder> does it there and leaves it; --lines says how it goes in JSON, a line each, for maker/window.py.
# Version:      0.1.0
# Created:      31-12-2026
# Author:       Sebastian Toyos
#
# The packers (pack*.py) make the files that come of spawn.mpq in a temporary folder. The rest of the disc is the kit that CMake's play_kit
# builds, and Janus's own satdisc_iso.c, called by ctypes, writes the image: the same bytes as CMake's play_disc with the same
# SOURCE_DATE_EPOCH. Without one the date is the version's, so every player's disc is the same.
import argparse
import contextlib
import ctypes
import errno
import hashlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from concurrent.futures import ThreadPoolExecutor, as_completed

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.dont_write_bytecode = True
import folders
import maker_texts

MPQ_SIZE = 25448219
MPQ_SHA256 = "64427cd7c1ba904eaa2e0031c16a6b136d0ecef9abc888c5ff8344b459356e38"
FULL_GAME_FROM = 400000000		# DIABDAT.MPQ has some 500 MB
DISC = "Diablo"
DATE = 1798675200			# 31-12-2026, the version's day (CMakeLists.txt, PLAY_DATE)
ROOM = 300000000
ERROR_SIZE = 1280			# satdisc_iso.h's SATDISC_ERROR_MAX
LIBRARY = {"win32": "satdisc.dll", "darwin": "libsatdisc.dylib"}.get(sys.platform, "libsatdisc.so")
# Of the whole, in hundredths: by the time each takes.
SHARES = {"check": 1, "extract": 8, "art": 38, "sound": 30, "still": 10, "title": 4, "ui": 4, "rest": 1, "image": 4}


class Wrong(Exception):
	"""What the player is told: a key of maker_texts.py's "wrong", and its detail."""
	def __init__(self, key, detail=""):
		super().__init__(key, detail)
		self.key, self.detail = key, detail


def mpq_check(path):
	if os.path.isdir(path):
		raise Wrong("isfolder", path)
	try:
		size = os.path.getsize(path)
		if size >= FULL_GAME_FROM:
			raise Wrong("fullgame")
		with open(path, "rb") as file:
			data = file.read()
	except OSError:
		raise Wrong("missing", path) from None
	if hashlib.sha256(data).hexdigest() == MPQ_SHA256:
		return
	if data[:4] == b"MPQ\x1a" and size < MPQ_SIZE:
		raise Wrong("cut", str(size))
	raise Wrong("other")


def kit_find(given):
	for folder in [given] if given else [folders.own("saturn"), folders.own("build-kit/play.kit")]:
		if os.path.isfile(os.path.join(folder, "image.txt")) and os.path.isdir(os.path.join(folder, "cd")):
			return folder
	raise Wrong("kit", given or "saturn")


def kit_read(kit):
	"""The files that the kit waits for, and its tracks: {the name in audio: the player's}."""
	files, tracks = [], {}
	with open(os.path.join(kit, "image.txt"), encoding="utf-8") as file:
		for line in file.read().splitlines():
			words = line.split(" ")
			if words[0] == "player" and len(words) == 3:
				tracks[words[1].removeprefix("audio/")] = words[2]
			elif words[0] == "player":
				files.append(words[1])
	return files, tracks


def library_open(work):
	"""Janus's satdisc_iso.c as a library: the package's, the build's, or compiled now."""
	for place in (LIBRARY, "build-maker/bin/Release/" + LIBRARY, "build-maker/bin/" + LIBRARY):
		if os.path.isfile(folders.own(place)):
			return ctypes.CDLL(folders.own(place))
	places = [folders.own("satdisc"), folders.own("janus/share/janus/disc")]
	if os.environ.get("JANUS"):
		places.append(os.path.join(os.environ["JANUS"], "share/janus/disc"))
	source = next((place for place in places if os.path.isfile(os.path.join(place, "satdisc_iso.c"))), None)
	if source is None:
		raise Wrong("library", "satdisc_iso.c")
	out = os.path.join(work, LIBRARY)
	try:
		subprocess.run([os.environ.get("CC", "cc"), "-O2", "-shared", "-fPIC", "-o", out, os.path.join(source, "satdisc_iso.c")], check=True,
			capture_output=True)
	except (OSError, subprocess.CalledProcessError) as error:
		raise Wrong("library", str(error)) from None
	return ctypes.CDLL(out)


def image_write(work, kit, cd, audio, count):
	"""The image, its tracks and its cue in work/image, by their names; the names, the cue's last."""
	library = library_open(work)
	text = ctypes.c_char_p
	library.satdisc_kit_image_player.argtypes = [text, text, text, ctypes.c_longlong, text, text, ctypes.c_void_p, ctypes.c_int, text, ctypes.c_size_t]
	library.satdisc_cue_file.argtypes = [text, text, ctypes.POINTER(text), ctypes.c_int, text, ctypes.c_size_t]
	wrong = ctypes.create_string_buffer(ERROR_SIZE)
	out = os.path.join(work, "image")
	os.makedirs(out)
	date = int(os.environ.get("SOURCE_DATE_EPOCH") or DATE)
	if library.satdisc_kit_image_player(kit.encode(), cd.encode(), audio.encode(), date, out.encode(), DISC.encode(), None, 0, wrong, ERROR_SIZE):
		raise Wrong("failed", wrong.value.decode(errors="replace"))
	tracks = []
	for number in range(1, count + 1):
		tracks.append("%s (Track %d).bin" % (DISC, number + 1))
		os.rename(os.path.join(out, "%s-%02d.bin" % (DISC, number)), os.path.join(out, tracks[-1]))
	cue = DISC + ".cue"
	if library.satdisc_cue_file(os.path.join(out, cue).encode(), (DISC + ".iso").encode(), (text * count)(*(track.encode() for track in tracks)), count,
			wrong, ERROR_SIZE):
		raise Wrong("failed", wrong.value.decode(errors="replace"))
	return [DISC + ".iso", *tracks, cue]


def disc_put(work, names, out):
	"""The disc in its folder: each file whole before it takes the place of the one before."""
	folder = os.path.join(out, DISC)
	parts = [os.path.join(folder, name + ".part") for name in names]
	try:
		os.makedirs(folder, exist_ok=True)
		if shutil.disk_usage(folder).free < sum(os.path.getsize(os.path.join(work, "image", name)) for name in names):
			raise Wrong("room", folder)
		for name, part in zip(names, parts):
			shutil.copyfile(os.path.join(work, "image", name), part)
		for name, part in zip(names, parts):
			try:
				os.replace(part, os.path.join(folder, name))
			except PermissionError:
				raise Wrong("busy", name) from None
	except OSError as error:
		raise Wrong("room" if error.errno == errno.ENOSPC else "write", folder) from None
	finally:
		for part in parts:
			with contextlib.suppress(OSError):
				os.remove(part)
	return folder


def packers(mpq_path):
	"""By their share's name. Each writes its files in folders.DISC and nothing else, so they go at once."""
	import packart
	import packcut
	import packlogic
	import packsound
	import packstill
	import packtitle
	import packui

	def rest():
		packlogic.played_write(folders.UPSTREAM, folders.SPAWN, folders.disc("LOGIC2.BIN"))
		packcut.pictures_write(folders.SPAWN, folders.DISC)

	return {"art": packart.main, "sound": lambda: packsound.sounds_write(mpq_path, folders.UPSTREAM, folders.disc("sound")),
		"still": packstill.notices_write, "title": packtitle.build, "ui": packui.main, "rest": rest}


def disc_make(mpq_path, out, kit, work, tell):
	"""tell(step, how much of the whole, 0 to 1)."""
	done, lock = {}, threading.Lock()

	def part(name, share, step):
		with lock:
			done[name] = SHARES[name] * share
			tell(step, sum(done.values()) / sum(SHARES.values()))

	part("check", 0, "check")
	mpq_check(mpq_path)
	kit = kit_find(kit)
	if shutil.disk_usage(work).free < ROOM:
		raise Wrong("room", work)
	part("check", 1, "extract")

	import mpq
	folders.MPQ, folders.SPAWN, folders.DISC, folders.LOOK = mpq_path, os.path.join(work, "spawn"), os.path.join(work, "disc"), None
	os.makedirs(folders.disc("sound/tracks"))
	mpq.files_write(mpq.Archive(mpq_path), mpq.names_read(), folders.SPAWN)
	part("extract", 1, "pack")

	folders.tell = lambda name, now, of: part(name, now / of, "pack")
	# What the packers print is for who changes them.
	with contextlib.redirect_stdout(io.StringIO()), ThreadPoolExecutor(len(SHARES)) as pool:
		jobs = {pool.submit(job): name for name, job in packers(mpq_path).items()}
		for job in as_completed(jobs):
			job.result()
			part(jobs[job], 1, "pack")

	part("image", 0, "image")
	cd, audio = os.path.join(work, "cd"), os.path.join(work, "audio")
	shutil.copytree(os.path.join(kit, "cd"), cd)
	os.makedirs(audio)
	files, tracks = kit_read(kit)
	made = {name: os.path.join(folder, name) for folder in (folders.DISC, folders.disc("art"), folders.disc("sound")) for name in os.listdir(folder)}
	for name in files:
		shutil.copyfile(made[name], os.path.join(cd, name))
	for name, track in tracks.items():
		shutil.copyfile(folders.disc("sound/tracks/" + track), os.path.join(audio, name))
	names = image_write(work, kit, cd, audio, len(tracks))
	part("image", .5, "image")
	folder = disc_put(work, names, out)
	part("image", 1, "image")
	return folder


def main():
	parser = argparse.ArgumentParser(description="Diablo's shareware on the Sega Saturn: the disc, made of your spawn.mpq")
	parser.add_argument("mpq", help="the shareware's spawn.mpq")
	parser.add_argument("out", help="the folder that the folder Diablo goes in")
	parser.add_argument("--kit", help=argparse.SUPPRESS)
	parser.add_argument("--work", help=argparse.SUPPRESS)
	parser.add_argument("--lang", choices=("en", "es"))
	parser.add_argument("--lines", action="store_true", help=argparse.SUPPRESS)
	args = parser.parse_args()
	said = maker_texts.texts(args.lang)
	console, began, last = sys.stdout, time.time(), [None]
	if args.lines:
		console.reconfigure(encoding="utf-8")

	def tell(step, share):
		if args.lines:
			print(json.dumps({"step": step, "share": round(share, 3)}), file=console, flush=True)
		elif step != last[0]:
			print("%3d%%  %s" % (100 * share, said[step]), file=console, flush=True)
		last[0] = step

	work = None
	try:
		if sys.version_info < (3, 12):
			raise Wrong("python")
		try:
			from PIL import Image
		except ImportError:
			raise Wrong("pillow") from None
		if not hasattr(Image.Image, "get_flattened_data"):
			raise Wrong("pillow")
		if args.work:
			work = os.path.abspath(args.work)
			os.makedirs(work)
		else:
			work = tempfile.mkdtemp(prefix="diablo-saturn-")
		folder = disc_make(os.path.abspath(args.mpq), os.path.abspath(args.out), args.kit and os.path.abspath(args.kit), work, tell)
	except Wrong as wrong:
		if args.lines:
			print(json.dumps({"wrong": wrong.key, "detail": wrong.detail}), file=console, flush=True)
		else:
			print(said["wrong"][wrong.key].format(wrong.detail), file=sys.stderr)
		return 1
	except (Exception, SystemExit) as error:
		detail = "%s: %s" % (type(error).__name__, error)
		if isinstance(error, OSError) and error.errno == errno.ENOSPC:
			key, detail = "room", work
		else:
			key = "failed"
		if args.lines:
			print(json.dumps({"wrong": key, "detail": detail}), file=console, flush=True)
		else:
			print(said["wrong"][key].format(detail), file=sys.stderr)
		return 1
	finally:
		if work and not args.work:
			shutil.rmtree(work, ignore_errors=True)
	if args.lines:
		print(json.dumps({"made": folder}), file=console, flush=True)
	else:
		print("%s (%s)" % (said["made"].format(folder), said["seconds"].format(time.time() - began)))
		print(said["next"])
		print(said["yours"])
	return 0


if __name__ == "__main__":
	sys.exit(main())
