"""
	Name:         packsound.py
	Description:  The sounds of the player's own spawn.mpq for game/sound.c: the effects every level needs (SFX.BIN), one file
	              of sounds for each kind of monster (<kind>.SND) and the music as CD audio tracks (tracks/*.WAV).
	              Usage: py -3.14t -I packsound.py <spawn.mpq> <DevilutionX folder> <out folder>
	Version:      0.2.0
	Created:      26-12-2026
	Modified:     31-12-2026 (0.2.0: tools/mp3.py in place of ffmpeg, and a function, for make_disc.py)
	Author:       Sebastian Toyos

	The samples are signed 8-bit, each one scaled to full range, with the level that brings it back in its entry: the SCSP's
	TL does that in 0.375 dB steps (ST-077-R2 p. 72), and a quiet sound keeps its eight bits. All numbers are big-endian.
	notes/sound.md has the formats.
"""

import array
import math
import os
import struct
import sys
import wave
from concurrent.futures import ThreadPoolExecutor

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import folders
import mp3
import mpq

THREADS = 10

# A slot plays at 44,100 * 2^oct * (1024 + fns) / 1024 Hz (ST-077-R2 p. 73). Each FNS is a multiple of 2^-oct: with low bits
# that the octave shifts out, chevoz played 8,000 Hz (fns 462) at 7,967. //? The console's own handling of those bits.
RATES = {"A": (11025, -2, 0), "B": (8010, -3, 464), "C": (5512, -3, 0)}

# Sound RAM is 512 KB, the driver takes some 11 KB, and what SFX.BIN leaves is for a level's monsters.
EFFECTS_BUDGET = 288000
EFFECTS_MOST = 112		# the entries game/sound.c keeps
TL_STEP = 0.375			# dB

# The effects that stay, the most needed first: (names that share it, rate, seconds at most). What doesn't fit the budget is
# left out and printed.
EFFECTS = [
	(("Walk",), "A", 1.0),
	(("Swing",), "A", 1.0),
	(("Swing2",), "A", 1.0),
	(("ShootBow",), "A", 0.5),
	(("WarriorDeath",), "B", 1.2),
	(("Warrior69",), "B", 0.8),			# the hero is hit
	(("Warrior69b",), "B", 0.8),
	(("Warrior68",), "B", 0.8),
	(("DoorOpen",), "B", 1.0),
	(("DoorClose",), "B", 0.8),
	(("ChestOpen",), "B", 1.0),
	(("BarrelBreak",), "B", 0.8),
	(("BarrelExpload",), "B", 0.9),
	(("ItemGold",), "B", 0.8),
	(("GrabItem",), "B", 0.5),
	(("Sarcophagus",), "B", 1.2),
	(("OperateLever",), "B", 0.7),
	(("TriggerTrap",), "B", 0.8),
	# What falls to the floor, by material: the flips.
	(("ItemSwordFlip", "ItemAxeFlip", "ItemAnvilFlip"), "B", 0.6),
	(("ItemArmorFlip", "ItemShieldFlip"), "B", 0.6),
	(("ItemLeatherFlip", "ItemCapFlip", "ItemBodyPartFlip", "ItemMushroomFlip"), "B", 0.6),
	(("ItemStaffFlip", "ItemBowFlip", "ItemSignFlip"), "B", 0.6),
	(("ItemRingFlip", "ItemRockFlip", "ItemBloodStoneFlip"), "B", 0.6),
	(("ItemPotionFlip",), "B", 0.6),
	(("ItemScrollFlip", "ItemBookFlip"), "B", 0.6),
	# And into the pack.
	(("ItemSword", "ItemAxe", "ItemAnvil"), "B", 0.5),
	(("ItemArmor", "ItemShield"), "B", 0.5),
	(("ItemLeather", "ItemCap", "ItemBodyPart", "ItemMushroom"), "B", 0.5),
	(("ItemStaff", "ItemBow", "ItemSign"), "B", 0.5),
	(("ItemRing", "ItemRock", "ItemBloodStone"), "B", 0.5),
	(("ItemPotion",), "B", 0.7),
	(("ItemScroll", "ItemBook"), "B", 0.5),
	# The spells of the first levels.
	(("SpellFirebolt",), "B", 0.8),
	(("SpellFireHit",), "B", 0.7),
	(("CastFire", "CastSpell"), "B", 1.1),
	(("CastHealing",), "B", 1.3),
	(("SpellChargedBolt",), "B", 0.9),
	(("SpellLightningHit",), "B", 0.5),
	(("CastLightning",), "B", 1.2),
	(("SpellHolyBolt",), "B", 0.9),
	(("SpellPortal",), "B", 0.8),
	(("CastSkill", "SpellRepair"), "B", 1.0),
	(("OperateShrine", "OperateShrine1"), "C", 1.7),
	(("OperateFountain",), "C", 1.2),
	# The hero's short lines.
	(("Warrior14", "Warrior14b", "Warrior14c"), "B", 1.5),	# can't carry any more
	(("Warrior15", "Warrior15b", "Warrior15c"), "B", 1.5),	# no room
	(("Warrior35",), "B", 1.2),				# not enough mana
	(("Warrior13",), "B", 1.9),				# can't use this yet
	(("Warrior34",), "B", 1.5),				# no spell ready
	(("Warrior27",), "B", 1.5),				# can't cast that here
	(("Warrior23",), "B", 1.3),				# can't open this
	# Less often heard.
	(("OperateCaldron",), "C", 1.4),
	(("OperateGoatShrine",), "C", 1.5),
	(("ReadBook",), "C", 2.2),
	(("MenuSelect",), "B", 0.5),
	(("MenuMove",), "B", 0.2),
	(("SpellTrapDisarm",), "B", 0.6),
	(("SpellTeleport",), "B", 0.7),
	(("SpellStoneCurse",), "B", 0.5),
	(("Warrior46",), "B", 1.6),				# just what I was looking for
	(("Cow1",), "C", 2.0),
	(("Cow2",), "C", 1.6),
]

# A monster's sounds: MonsterSound's order, the letters of Source/monster.cpp's InitMonsterSND.
KINDS = "ahds"
MONSTER_RATES = {"a": "A", "h": "A", "d": "B", "s": "B"}
MONSTER_SECONDS = {"a": 1.0, "h": 0.8, "d": 1.1, "s": 1.1}

MUSIC = [("stowne", "TOWN"), ("slvla", "DUNGEON"), ("sintro", "INTRO")]


def decode(data, rate):
	return mp3.pcm_resample(mp3.mp3_decode(data), rate)


def sample_make(data, rate_name, seconds):
	"""The 8-bit sample and its TL: silence cut off both ends, faded out where it is cut short."""
	rate = RATES[rate_name][0]
	wide = decode(data, rate)
	peak = max(1, max(abs(v) for v in wide))
	first, end = 0, len(wide)
	while first < end and abs(wide[first]) < peak * 0.01:
		first += 1
	while end > first and abs(wide[end - 1]) < peak * 0.02:
		end -= 1
	wide = wide[first:min(end, first + int(seconds * rate), first + 0xFFFE)]
	fade = min(len(wide), rate // 50)
	for i in range(fade):
		wide[len(wide) - fade + i] = wide[len(wide) - fade + i] * (fade - i - 1) // fade
	scale = 127 / peak
	out = bytes((max(-127, min(127, round(v * scale))) & 0xFF) for v in wide)
	if len(out) & 1:
		out += b"\0"
	tl = min(255, round(20 * math.log10(32768 / peak) / TL_STEP))
	return out, tl


def effects_pack(archive, rows, pool):
	number = {row[0]: i for i, row in enumerate(rows)}

	def one(item):
		names, rate, seconds = item
		path = rows[number[names[0]]][2].lower()[:-4] + ".mp3"
		if archive.find(path) is None:
			return None
		return sample_make(archive.read(path), rate, seconds)

	made = list(pool.map(one, EFFECTS))
	entries, data, left = [], bytearray(), []
	for (names, rate, _), sample in zip(EFFECTS, made):
		if sample is None:
			left.append(names[0] + " (not in the archive)")
			continue
		samples, tl = sample
		header = 8 + 12 * (len(entries) + len(names))
		if header + len(data) + len(samples) > EFFECTS_BUDGET or len(entries) + len(names) > EFFECTS_MOST:
			left.append(names[0])
			continue
		_, oct_, fns = RATES[rate]
		for name in names:
			entries.append((number[name], fns, len(data), len(samples), oct_, tl))
		data += samples
	entries.sort()
	out = bytearray(struct.pack(">4sHH", b"DSFX", len(entries), 0))
	for ident, fns, offset, length, oct_, tl in entries:
		out += struct.pack(">HHIHbB", ident, fns, offset, length, oct_, tl)
	return out + data, entries, left


def monster_pack(archive, stem):
	"""One kind's file: the header, the first variant of each sound (all a level needs) and then the second."""
	entries = [(0, 0, 0, 0, 0)] * 8
	parts = [bytearray(), bytearray()]
	for variant in range(2):
		for kind, letter in enumerate(KINDS):
			path = "monsters\\%s%s%d.mp3" % (stem, letter, variant + 1)
			if archive.find(path) is None:
				continue
			rate = MONSTER_RATES[letter]
			samples, tl = sample_make(archive.read(path), rate, MONSTER_SECONDS[letter])
			_, oct_, fns = RATES[rate]
			entries[kind * 2 + variant] = (len(parts[variant]), len(samples), fns, oct_, tl)
			parts[variant] += samples
	if not parts[0]:
		return None
	out = bytearray(struct.pack(">4sII", b"DMON", len(parts[0]), len(parts[1])))
	for i, (offset, length, fns, oct_, tl) in enumerate(entries):
		if length and i & 1:
			offset += len(parts[0])
		out += struct.pack(">IHHbBH", offset, length, fns, oct_, tl, 0)
	return bytes(out + parts[0] + parts[1]), len(parts[0]), len(parts[1])


def monster_stems(tree):
	rows = [line.split("\t") for line in open(os.path.join(tree, "assets/txtdata/monsters/monstdat.tsv"), encoding="utf8").read().splitlines()]
	sound, assets = rows[0].index("soundSuffix"), rows[0].index("assetsSuffix")
	return sorted({(row[sound] or row[assets]).lower() for row in rows[1:]})


def music_write(archive, name, path, pool):
	"""One channel's samples on both, at half the power each, as ffmpeg gave them and the levels were chosen by."""
	one = mp3.pcm_resample(mp3.mp3_decode(archive.read("music\\%s.mp3" % name), pool), 44100, pool, math.sqrt(.5))
	samples = array.array("h", bytes(4 * len(one)))
	samples[::2] = samples[1::2] = one
	if sys.byteorder == "big":
		samples.byteswap()
	with wave.open(path, "wb") as out:
		out.setnchannels(2)
		out.setsampwidth(2)
		out.setframerate(44100)
		out.writeframes(samples.tobytes())
	return len(samples) // 2 / 44100


def sounds_write(archive_path, tree, out_folder):
	archive = mpq.Archive(archive_path)
	os.makedirs(os.path.join(out_folder, "tracks"), exist_ok=True)
	rows = [line.split("\t") for line in open(os.path.join(tree, "assets/txtdata/sound/effects.tsv"), encoding="utf8").read().splitlines()][1:]
	with ThreadPoolExecutor(THREADS) as pool:
		sfx, entries, left = effects_pack(archive, rows, pool)
		with open(os.path.join(out_folder, "SFX.BIN"), "wb") as out:
			out.write(sfx)
		print("SFX.BIN %d bytes, %d ids, %d samples" % (len(sfx), len(entries), len({e[2] for e in entries})))
		print("left out:", ", ".join(left) or "nothing")

		stems = monster_stems(tree)
		sizes = []
		steps = len(stems) + len(MUSIC)
		for number, (stem, made) in enumerate(zip(stems, pool.map(lambda s: monster_pack(archive, s), stems))):
			folders.tell("sound", number + 1, steps)
			if made is None:
				continue
			data, first, second = made
			name = stem.split("\\")[-1].upper() + ".SND"
			with open(os.path.join(out_folder, name), "wb") as out:
				out.write(data)
			sizes.append((first, second, name))
			print("%-12s %6d bytes: %6d first variants, %6d second" % (name, len(data), first, second))
		most = sorted((s for s in sizes if s[2] != "GOLM.SND"), reverse=True)[:8]
		print("the 8 largest kinds: %d bytes of first variants, %d with the second" % (sum(s[0] for s in most), sum(s[0] + s[1] for s in most)))

		for number, (name, disc) in enumerate(MUSIC):
			folders.tell("sound", len(stems) + number + 1, steps)
			path = os.path.join(out_folder, "tracks", disc + ".WAV")
			seconds = music_write(archive, name, path, pool)
			print("tracks/%s.WAV %.1f s, %d bytes" % (disc, seconds, os.path.getsize(path)))


if __name__ == "__main__":
	sounds_write(sys.argv[1], sys.argv[2], sys.argv[3])
