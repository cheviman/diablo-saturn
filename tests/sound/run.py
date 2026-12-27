"""
	Name:         run.py
	Description:  Runs the test disc in the headless emulator, recording its audio, and compares what was recorded with the
	              originals decoded from spawn.mpq. From the project's folder: py -3.14t -u -I tests/sound/run.py [--check]
	              (--check: only the comparison, on the last run's files).
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import array
import itertools
import math
import os
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(HERE, "tools"))
sys.path.insert(0, os.path.join(HERE, "../sonic2-saturn/saturn/tools/check"))
import emulator
import mpq

BASE = os.path.join(HERE, "build-sound", "run")
RATE = 44100
# samples of audio a field of the emulator's: an NTSC console's 263 lines of 1,820 clocks at 28.63636 MHz
FRAME = 44100 * 263 * 1820 / 28636360
FOLDERS = ["zombie\\zombie", "skelaxe\\sklax", "falsword\\fall", "bat\\bat"]
LETTERS = "ahds"
# The list after the program's "G 8".
FOLDERS_MANY = FOLDERS + ["falspear\\phall", "scav\\scav", "skelbow\\sklbw", "skelsd\\sklsr"]
# The rates tools/packsound.py gives the sounds: the reference is brought to them, as the sample was.
RATE_A, RATE_B = 11025, 8010
MONSTER_RATES = (RATE_A, RATE_A, RATE_B, RATE_B)
CONTROL = "sfx\\items\\flipscrl.mp3"


def run():
	emulator.room()
	start = time.time()
	done = subprocess.run([emulator.EMULATOR, os.path.join(HERE, "build-sound", "soundtest.cue"), "9000", emulator.BIOS, "--cart", "ram-4m",
		"--audio", BASE + ".wav", "--sci-out", BASE + ".sci", "--sci-until", "END"], capture_output=True, text=True,
		creationflags=subprocess.IDLE_PRIORITY_CLASS)
	print("emulator: code %08X, %.0f s %s" % (done.returncode & 0xFFFFFFFF, time.time() - start, done.stderr[-300:]))


def lines_read():
	"""(frame, line) of what the program said."""
	out, text, frame = [], "", None
	for row in open(BASE + ".sci"):
		fields = row.split()
		if len(fields) != 4:
			continue
		if frame is None:
			frame = int(fields[0])
		char = chr(int(fields[3], 16))
		if char == "\n":
			out.append((frame, text))
			text, frame = "", None
		elif char != "\r":
			text += char
	return out


def wav_read(path):
	data = open(path, "rb").read()
	at = data.index(b"data") + 8
	samples = array.array("f")
	samples.frombytes(data[at:at + (len(data) - at) // 8 * 8])
	return samples[0::2], samples[1::2]


def decode(data, rate):
	done = subprocess.run(["ffmpeg", "-v", "error", "-i", "pipe:0", "-ac", "1", "-ar", str(rate), "-f", "s16le", "pipe:1"],
		input=data, capture_output=True, check=True)
	return done.stdout


def reference(data, rate, seconds):
	"""The original at the sample's rate and back at 44,100 Hz, from its first sound."""
	low = decode(data, rate)
	wide = array.array("h")
	wide.frombytes(low)
	peak = max(1, max(abs(v) for v in wide))
	first = next(i for i, v in enumerate(wide) if abs(v) >= peak * 0.01)
	done = subprocess.run(["ffmpeg", "-v", "error", "-f", "s16le", "-ar", str(rate), "-ac", "1", "-i", "pipe:0", "-ar", str(RATE), "-f", "f32le", "pipe:1"],
		input=wide[first:first + int(seconds * rate)].tobytes(), capture_output=True, check=True)
	out = array.array("f")
	out.frombytes(done.stdout)
	return out


def envelope(samples, block=44):
	return [math.sqrt(sum(v * v for v in samples[i:i + block]) / block) for i in range(0, len(samples) - block + 1, block)]


def correlation(a, b):
	n = min(len(a), len(b))
	ab = math.sumprod(a[:n], b[:n])
	aa = math.sumprod(a[:n], a[:n])
	bb = math.sumprod(b[:n], b[:n])
	return (ab / math.sqrt(aa * bb) if aa > 0 and bb > 0 else 0.0), (ab / bb if bb > 0 else 0.0)


def find(recorded, ref, expected, before, after):
	"""Where ref is in recorded, from expected - before to expected + after: every lag, by the samples' correlation. An
	envelope's best place isn't near enough for that in a sound with a soft start."""
	low = max(0, expected - before)
	part = recorded[low:expected + after + len(ref)]
	squares = array.array("d", itertools.accumulate((v * v for v in part), initial=0.0))
	n = len(ref)

	def at(i):
		energy = squares[i + n] - squares[i]
		return math.sumprod(part[i:i + n], ref) / math.sqrt(energy) if energy > 1e-9 else 0.0

	lag = low + max(range(len(part) - n + 1), key=at)
	score, gain = correlation(recorded[lag:lag + n], ref)
	return lag, score, gain, correlation(envelope(recorded[lag:lag + n]), envelope(ref))[0]


def decibels(x):
	return 20 * math.log10(x) if x > 1e-9 else -999.0


def check():
	lines = lines_read()
	for _, line in lines:
		if line[:1] != "E":
			print(" ", line)
	left, right = wav_read(BASE + ".wav")
	print("recorded %.1f s, peak %.3f, samples at full scale %d" % (len(left) / RATE, max(max(map(abs, left)), max(map(abs, right))),
		sum(1 for side in (left, right) for v in side if abs(v) >= 0.999)))
	mono = array.array("f", ((a + b) / 2 for a, b in zip(left, right)))

	archive = mpq.Archive(os.path.join(HERE, "data", "spawn.mpq"))
	tsv = os.path.join(HERE, "upstream/devilutionx/assets/txtdata/sound/effects.tsv")
	rows = [line.split("\t") for line in open(tsv, encoding="utf8").read().splitlines()][1:]

	many = next((f for f, line in lines if line == "G 8"), 10 ** 9)

	def one(entry):
		frame, line = entry
		effect, folder, kind, variant, volume, pan = map(int, line.split()[1:])
		if effect >= 0:
			if effect >= len(rows) or archive.find(rows[effect][2].lower()[:-4] + ".mp3") is None:
				return None
			name = rows[effect][0]
			path, rate = rows[effect][2].lower()[:-4] + ".mp3", RATE_A if name in ("Walk", "Swing", "ShootBow") else RATE_B
		else:
			stem = (FOLDERS_MANY if frame >= many else FOLDERS)[folder]
			path, rate = "monsters\\%s%s%d.mp3" % (stem, LETTERS[kind], variant + 1), MONSTER_RATES[kind]
			name = "%s %s%d" % (stem.split("\\")[-1], LETTERS[kind], variant + 1)
		ref = reference(archive.read(path), rate, 0.45)
		side = left if pan < 0 else right if pan > 0 else mono
		# The line is said as the sound is asked for: the slot starts within a few fields.
		lag, score, gain, shape = find(side, ref, round(frame * FRAME), 1500, 4500)
		control = reference(archive.read(CONTROL if "flipswor" not in path else "sfx\\misc\\swing.mp3"), rate, 0.45)
		_, other, _, other_shape = find(side, control, round(frame * FRAME), 1500, 4500)
		sides = [correlation(part[lag:lag + len(ref)], ref)[1] for part in (left, right)]
		return ("%-18s vol %6d pan %5d: samples %.3f envelope %.3f (control %.3f %.3f), %5.1f ms after, L %6.1f R %6.1f dB" % (
			name, volume, pan, score, shape, other, other_shape, (lag - round(frame * FRAME)) / RATE * 1000, decibels(sides[0]), decibels(sides[1])),
			score, other)

	events = [entry for entry in lines if entry[1].startswith("E ")]
	with ThreadPoolExecutor(10) as pool:
		results = [r for r in pool.map(one, events) if r is not None]
	for text, _, _ in results:
		print(text)
	print("effects: %d, samples' correlation %.3f to %.3f, the control's %.3f at most" % (len(results), min(r[1] for r in results),
		max(r[1] for r in results), max(r[2] for r in results)))

	# The music: a second of it 0.5 s and 4 s in. The same lag at both is the same speed. After the level and after a read
	# of the program's, the dungeon's starts again by itself.
	town = track_read("TOWN")
	dungeon = track_read("DUNGEON")
	for mark, track, control, name in (("M 0", town, dungeon, "the town's"), ("W level", dungeon, town, "after sound_level()"),
		("W read", dungeon, town, "after the program's read")):
		frame = round(next(f for f, line in lines if line == mark) * FRAME)
		# A track that started again did so before the mark, by sound_level() itself, or within 2 s after it.
		before, after = (RATE // 2, 2 * RATE) if mark != "M 0" else (0, RATE)
		first = next(i for i, v in enumerate(track) if abs(v) > 0.004)
		for at in ((RATE // 2, 2 * RATE) if mark != "M 0" else (RATE // 2, 4 * RATE)):
			lag, score, gain, shape = find(left, track[first + at:first + at + RATE // 2], frame + at, before, after)
			print("music %-25s at %.1f s: samples %.3f (control %.3f), %.1f dB, the track's start %.2f s after the mark" % (name,
				at / RATE, score, find(left, control[first + at:first + at + RATE // 2], frame + at, before, after)[1], decibels(gain),
				(lag - first - at - frame) / RATE))


def track_read(name, seconds=8, side=0):
	wide = array.array("h")
	with open(os.path.join(HERE, "data/disc/sound/tracks", name + ".WAV"), "rb") as f:
		wide.frombytes(f.read(44 + 4 * seconds * RATE)[44:])
	return array.array("f", (v / 32768 for v in wide[side::2]))


if __name__ == "__main__":
	if "--check" not in sys.argv:
		run()
	check()
