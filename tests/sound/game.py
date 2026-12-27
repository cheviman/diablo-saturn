"""
	Name:         game.py
	Description:  The sound inside the played game: runs a play disc made with -DPLAY_SOUND_SAY=ON, which says each sound it asks for,
	              recording its audio, and looks for each one's original at that moment. From the project's folder:
	              B=build-snd py -3.14t -u -I tests/sound/game.py [--check] [frames]
	              Other sounds and the music play at once, so what is told is whether the best place in 0.6 s at most is where it was asked
	              for, against the same search with another sound (the control).
	Version:      0.1.0
	Created:      27-12-2026
	Author:       Sebastian Toyos
"""
import array
import math
import os
import re
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import run as test

ROOT = test.HERE
BUILD = os.path.join(ROOT, os.environ.get("B", "build-snd"))
BASE = os.path.join(BUILD, "sound")
RATE = test.RATE
# How far around the asking the search goes, and how far from it is still that sound: the line is said just after the slot starts,
# within a field or two of the picture's count.
AROUND, NEAR = round(0.3 * RATE), (round(-0.040 * RATE), round(0.040 * RATE))
LONG = 0.3
KEY_MONSTER = 0x8000


def record(frames):
	test.emulator.room()
	start = time.time()
	done = subprocess.run([test.emulator.EMULATOR, os.path.join(BUILD, "play.cue"), str(frames), test.emulator.BIOS, "--cart", "ram-4m",
		"--audio", BASE + ".wav", "--sci-out", BASE + ".sci"], capture_output=True, text=True, creationflags=subprocess.IDLE_PRIORITY_CLASS)
	print("emulator: code %08X, %.0f s %s" % (done.returncode & 0xFFFFFFFF, time.time() - start, done.stderr[-300:]))


def check():
	test.BASE = BASE
	left, right = test.wav_read(BASE + ".wav")
	mono = array.array("f", ((a + b) / 2 for a, b in zip(left, right)))
	print("recorded %.1f s, peak %.3f, samples at full scale %d" % (len(left) / RATE, max(max(map(abs, left)), max(map(abs, right))),
		sum(1 for side in (left, right) for v in side if abs(v) >= 0.999)))
	archive = test.mpq.Archive(os.path.join(ROOT, "data", "spawn.mpq"))
	with open(os.path.join(ROOT, "upstream/devilutionx/assets/txtdata/sound/effects.tsv"), encoding="utf8") as file:
		rows = [line.split("\t") for line in file.read().splitlines()][1:]
	with open(os.path.join(ROOT, "upstream/devilutionx/assets/txtdata/monsters/monstdat.tsv"), encoding="utf8") as file:
		paths = {m[1].split("\\")[-1].upper()[:8] + ".SND": m[1] for m in re.finditer(r"\t(\w+\\\w+)(?=\t)", file.read())}
	folders, events, music = {}, [], []
	for frame, line in test.lines_read():
		part = line.split()
		if line.startswith("L "):
			folders[int(part[1])] = part[2]
		elif line.startswith("M "):
			music.append((frame, int(part[1])))
		elif re.fullmatch(r"E \d+ \d+ -?\d+ -?\d+", line):
			key, slot, volume, pan = map(int, part[1:])
			if key & KEY_MONSTER:
				n = key & ~KEY_MONSTER
				stem = paths[folders[n // 8]]
				events.append((frame, "monsters\\%s%s%d.mp3" % (stem, test.LETTERS[n % 8 // 2], n % 2 + 1), test.MONSTER_RATES[n % 8 // 2], volume, pan))
			else:
				events.append((frame, rows[key][2].lower()[:-4] + ".mp3", test.RATE_A if rows[key][0] in ("Walk", "Swing", "ShootBow") else test.RATE_B, volume, pan))
	print("%d sounds asked for, %d kinds; the music asked for at %s" % (len(events), len({e[1] for e in events}), music))

	# The music from its start, 2 s after it was asked for, and out of the recording from there to the next one: a step is a thud under it.
	for i, (frame, track) in enumerate(music):
		at = round(frame * test.FRAME)
		until = min(round(music[i + 1][0] * test.FRAME) if i + 1 < len(music) else len(left), len(left))
		if track not in (2, 3) or until - at < 6 * RATE:
			continue
		mine, control = (test.track_read(n, 100) for n in (("TOWN", "DUNGEON") if track == 2 else ("DUNGEON", "TOWN")))
		found = [test.find(left, t[2 * RATE:3 * RATE], at + 2 * RATE, RATE, RATE) for t in (mine, control)]
		print("music %d asked at frame %d: %.3f, %.2f s after (control %.3f)" % (track, frame, found[0][1], (found[0][0] - at) / RATE - 2, found[1][1]))
		if found[0][1] < 0.9:
			continue
		first = found[0][0] - 2 * RATE
		length = min(until - first, len(mine))
		# Each side has its own part of the track: the gain is what the two have in common.
		for side, part in ((left, mine), (right, test.track_read(("TOWN", "DUNGEON")[track - 2], 100, 1))):
			gain = test.correlation(side[first + 2 * RATE:first + 3 * RATE], part[2 * RATE:3 * RATE])[1]
			before = math.sqrt(math.sumprod(side[first:first + length], side[first:first + length]))
			for k in range(max(0, -first), length):
				side[first + k] -= part[k] * gain
			print("  taken out: %.2f of the level is left" % (math.sqrt(math.sumprod(side[first:first + length], side[first:first + length])) / before))
	mono = array.array("f", ((a + b) / 2 for a, b in zip(left, right)))

	names = sorted({(e[1], e[2]) for e in events})
	with ThreadPoolExecutor(16) as pool:
		originals = dict(zip(names, pool.map(lambda n: test.reference(archive.read(n[0]), n[1], LONG), names)))

		def one(event):
			frame, path, rate, volume, pan = event
			at = round(frame * test.FRAME)
			if at + AROUND + LONG * RATE + 1 > len(left):
				return None
			side = left if pan < 0 else right if pan > 0 else mono
			other = names[(names.index((path, rate)) + len(names) // 2) % len(names)]
			# The same sound asked for again soon (the steps, every 0.2 s) is just as good a find: no farther than half way to it.
			around = min([AROUND] + [round(abs(e[0] - frame) * test.FRAME / 2) for e in events if e[1] == path and e[0] != frame])
			found = [test.find(side, originals[n], at, around, around) for n in ((path, rate), other)]
			return event, [(f[0] - at, f[1]) for f in found]

		results = [r for r in pool.map(one, events) if r is not None]
	near = [[NEAR[0] <= r[1][i][0] <= NEAR[1] for r in results] for i in (0, 1)]
	for (event, found), good in zip(results, near[0]):
		print("%6d %-34s vol %6d pan %5d: %.3f at %6.1f ms (control %.3f at %6.1f) %s" % (event[0], event[1], event[3], event[4], found[0][1],
			found[0][0] / RATE * 1000, found[1][1], found[1][0] / RATE * 1000, "" if good else "<-- elsewhere"))
	mean = [sum(r[1][i][1] for r in results) / len(results) for i in (0, 1)]
	print("in their place: %d of %d, correlation %.3f; the control %d, %.3f" % (sum(near[0]), len(results), mean[0], sum(near[1]), mean[1]))


if __name__ == "__main__":
	if "--check" not in sys.argv:
		record(next((a for a in sys.argv[1:] if a.isdigit()), "8000"))
	check()
