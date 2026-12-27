"""
	Name:         goes_on.py
	Description:  The music across a read of the disc: runs a play disc made with -DPLAY_SOUND_SAY=ON whose pads change the hero's weapon
	              twice in the town (tests/play/wear2.txt), records it, and tells where the town's track was cut by each change and where
	              it came back. From the project's folder:
	              B=build-music py -3.14 -u -I tests/sound/goes_on.py [--check] [--restarts] [frames]
	              (py -3.14 is the one with numpy.) It has to come back where it was cut, reach its end and begin again. --restarts is for the control, a disc without
	              sound_disc_take(): there it has to come back at its start, and 0 is given back when it does.
	Version:      0.1.0
	Created:      27-12-2026
	Author:       Sebastian Toyos
"""
import os
import sys

import numpy

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import game
import run as test

RATE = test.RATE
TRACK, NAME = 2, "TOWN"
BLOCK = RATE // 50
# A block is the track's when it is this alike: the effects sound over it.
ALIKE, FOUND = 0.6, 0.9
# An effect may cover it for less than this.
HOLE = 10 * BLOCK
# What is looked for: half a second of the track, from a second after the place, between the sounds of the change and of the next button.
AFTER, LONG = RATE, RATE // 2
WAIT = 4 * RATE
# Less than this in a whole piece is silence, which is like nothing.
SILENT = 1e-6
# A sector is 1/75 s, and the place is the one the drive was in; the cut and the coming back are each known to a block.
NEAR = 2 * BLOCK + RATE // 75


def find(side, piece, at, until):
	"""Where piece is best heard in side, from at to until, and how alike: every lag, by the samples' correlation."""
	at = max(0, at)
	part, ref = (numpy.asarray(s, dtype=float) for s in (side[at:until + len(piece)], piece))
	size = 1 << (len(part) + len(ref)).bit_length()
	lags = len(part) - len(ref) + 1
	alike = numpy.fft.irfft(numpy.fft.rfft(part, size) * numpy.conj(numpy.fft.rfft(ref, size)), size)[:lags]
	squares = numpy.concatenate([[0.0], numpy.cumsum(part * part)])
	energy = squares[len(ref):] - squares[:lags]
	score = numpy.where(energy > SILENT, alike / numpy.sqrt(numpy.maximum(energy, SILENT) * numpy.dot(ref, ref)), 0.0)
	best = int(numpy.argmax(score))
	return at + best, float(score[best])


def main():
	if "--check" not in sys.argv:
		game.record(next((a for a in sys.argv[1:] if a.isdigit()), "7000"))
	restarts = "--restarts" in sys.argv
	test.BASE = game.BASE
	left, _ = test.wav_read(game.BASE + ".wav")
	track = test.track_read(NAME, 100)
	said = [(frame, line) for frame, line in test.lines_read() if line[:2] in ("M ", "G ")]
	print("recorded %.1f s, the track %.1f s; said: %s" % (len(left) / RATE, len(track) / RATE, said))
	# The loading stops the first asking, and the track begins with the level: the last one before the two changes.
	begins, changes = said[-3], said[-2:]
	good = begins[1] == "M %d" % TRACK and all(line[0] == ("M" if restarts else "G") for _, line in changes)

	def heard(place, at, until):
		"""Where the track from place is, from at to until: the recording's sample for the track's sample 0, how alike."""
		lag, score = find(left, track[place + AFTER:place + AFTER + LONG], at + AFTER, until + AFTER)
		return lag - AFTER - place, score

	origin, score = heard(0, round(begins[0] * test.FRAME), round(begins[0] * test.FRAME) + 2 * RATE)
	since = origin
	print("the track begins at %.2f s: %.3f" % (origin / RATE, score))
	for frame, line in changes:
		at = round(frame * test.FRAME)
		cut = None
		# Until the first hole: past it a block is like the track's by chance now and then.
		for block in range(max(at - WAIT, since), at + RATE, BLOCK):
			place = block - origin
			if place >= 0 and test.correlation(left[block:block + BLOCK], track[place:place + BLOCK])[0] >= ALIKE:
				cut = block + BLOCK
			elif cut is not None and block - cut >= HOLE:
				break
		if cut is None:
			print("%s: the track wasn't playing" % line)
			return False
		place = cut - origin
		there, first = heard(max(0, place - RATE // 10), cut, cut + WAIT), heard(0, cut, cut + WAIT)
		print("%s, frame %d: cut at %.2f s of the track; from there again: %.3f; from its start: %.3f" % (line, frame, place / RATE, there[1], first[1]))
		origin, score = first if restarts else there
		good = good and score >= FOUND and (first if not restarts else there)[1] < FOUND
		if score < FOUND:
			return False
		# The first block that is the track's again, in its new place.
		back = next(b for b in range(cut, cut + WAIT, BLOCK) if b >= origin
			and test.correlation(left[b:b + BLOCK], track[b - origin:b - origin + BLOCK])[0] >= ALIKE)
		since = back
		skipped = back - origin - (0 if restarts else place)
		print("  back %.2f s later, %+.3f s from %s" % ((back - cut) / RATE, skipped / RATE, "its start" if restarts else "where it was cut"))
		good = good and abs(skipped) <= NEAR
	end = origin + len(track)
	if end + 5 * RATE > len(left):
		print("the recording ends before the track does")
		return False
	again, score = heard(0, end - RATE, end + 3 * RATE)
	print("the track ends at %.2f s and is heard from its start again %+.2f s from there: %.3f" % (end / RATE, (again - end) / RATE, score))
	return good and score >= FOUND


if __name__ == "__main__":
	right = main()
	print("goes_on: %s" % ("as it must" if right else "WRONG"))
	sys.exit(0 if right else 1)
