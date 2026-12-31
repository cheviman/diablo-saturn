"""
	Name:         mp3_same.py
	Description:  How far tools/mp3.py is from FFmpeg, which has to be in the PATH: py -3.14t tools/mp3_same.py <spawn.mpq> [names of sounds].
	              For each sound, decoded to floats and then at each rate the disc uses: the samples that differ and by how much at most.
	              It fails if the lengths aren't the same, or one is over 1 of 32768 away.
	Version:      0.1.0
	Created:      31-12-2026
	Author:       Sebastian Toyos
"""
import array
import subprocess
import sys

import mp3
import mpq

NAMES = ["sfx\\items\\invgrab.mp3", "sfx\\misc\\walk1.mp3", "music\\sintro.mp3"]
RATES = (44100, 11025, 8010, 5512)
FLOAT_MOST = 1e-5	# of full scale: a sixth of a step of 16 bits is the most that may move a rounding


def ffmpeg(data, kind, code, *more):
	out = subprocess.run(["ffmpeg", "-v", "error", "-i", "-", *more, "-f", kind, "-"], input=data, capture_output=True, check=True).stdout
	return array.array(code, out)


def main():
	archive, wrong = mpq.Archive(sys.argv[1]), 0
	for name in sys.argv[2:] or NAMES:
		data = archive.read(name)
		ours, theirs = mp3.mp3_decode(data), ffmpeg(data, "f32le", "f")
		most = max(map(lambda a, b: abs(a - b), ours, theirs))
		wrong += len(ours) != len(theirs) or most > FLOAT_MOST
		print("%s: %d samples and %d, at most %.1e away" % (name, len(ours), len(theirs), most))
		for rate in RATES:
			here, there = mp3.pcm_resample(ours, rate), ffmpeg(data, "s16le", "h", "-ar", str(rate))
			away = [abs(a - b) for a, b in zip(here, there)]
			wrong += len(here) != len(there) or max(away) > 1
			print("	%5d: %d samples and %d, %d differ, by %d at most" % (rate, len(here), len(there), sum(map(bool, away)), max(away)))
	return bool(wrong)


if __name__ == "__main__":
	sys.exit(main())
