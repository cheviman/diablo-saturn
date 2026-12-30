"""
	Name:         film.py
	Description:  Films a disc with its sound, by chevoz's libretro core:
	              py -3.14t -u tools/film.py <out.mkv> <first> <last> [<pads>]
	              <first> and <last> are fields from the power on, <pads> a file of drive.py's out/drive (the frame and its buttons). The film is
	              the console's own dots, at its 59.94 fields a second; tools/cut.py makes the post's video from it. B is the build's folder
	              (build-pad), STILLS some fields apart by commas, that also go to <out>-<field>.png. CORE and SATURN_BIOS say where
	              the core and the BIOS are.
	Version:      0.1.0
	Created:      30-12-2026 (from chase-saturn's)
	Author:       Sebastian Toyos
"""
import ctypes as c
import json
import os
import shutil
import subprocess
import sys
import wave

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BESIDE = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(BESIDE, "sonic2-saturn/saturn/tools/check"))
import emulator

CORE = os.environ.get("CORE", os.path.join(BESIDE, "wt-chevoz-r1228/build/chevoz_libretro.dll"))
DISC = os.path.join(HERE, os.environ.get("B", "build-pad"), "play.cue")
# libretro.h's button for each of drive.py's letters, by the core's own map (libretro_core.cpp, FIRST_BYTE and SECOND_BYTE).
BUTTONS = {"A": 0, "B": 8, "C": 11, "X": 1, "Y": 9, "Z": 10, "S": 3, "U": 4, "D": 5, "L": 6, "R": 7, "Q": 12, "W": 13}
GET_SYSTEM_DIRECTORY, SET_PIXEL_FORMAT, GET_VARIABLE, GET_SAVE_DIRECTORY = 9, 10, 15, 31
XRGB8888 = 1
OPTIONS = {b"chevoz_cartridge": b"ram-4m"}
SIZE = (704, 480)	# every mode goes inside it, in its middle: one film, whatever the screen's mode
RATE = 44100


class Game(c.Structure):
	_fields_ = [("path", c.c_char_p), ("data", c.c_void_p), ("size", c.c_size_t), ("meta", c.c_char_p)]


class Variable(c.Structure):
	_fields_ = [("key", c.c_char_p), ("value", c.c_char_p)]


def main():
	out, first, last = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
	moves = {}
	if len(sys.argv) > 4:
		with open(sys.argv[4]) as file:
			moves = {int(at): held for at, held in (move.split(":") for move in json.load(file)[1])}
	stills = {int(field) for field in os.environ.get("STILLS", "").split(",") if field}
	# A folder of its own for each film: the core writes there.
	system = out + ".system"
	os.makedirs(system, exist_ok=True)
	shutil.copy(emulator.BIOS, system)
	emulator.room()
	# The machine is shared, as for drive.py's emulator.
	if os.name == "nt":
		c.windll.kernel32.SetPriorityClass(c.c_void_p(-1), subprocess.IDLE_PRIORITY_CLASS)
	core = c.CDLL(CORE)
	state = {"field": 0, "held": set(), "size": None, "film": None}
	sound = wave.open(out + ".wav", "wb")
	sound.setnchannels(2)
	sound.setsampwidth(2)
	sound.setframerate(RATE)
	where = c.c_char_p(system.encode())
	parts, films = [], []

	def environment(command, data):
		command &= 0xFFFF
		if command in (GET_SYSTEM_DIRECTORY, GET_SAVE_DIRECTORY):
			c.cast(data, c.POINTER(c.c_char_p))[0] = where
			return True
		if command == GET_VARIABLE:
			variable = c.cast(data, c.POINTER(Variable))[0]
			variable.value = OPTIONS.get(variable.key)
			return variable.value is not None
		return command == SET_PIXEL_FORMAT and c.cast(data, c.POINTER(c.c_int))[0] == XRGB8888

	def video(data, width, height, pitch):
		field = state["field"]
		if not data or not first <= field < last:
			return
		if state["size"] != (width, height):
			print("field %d: %d x %d" % (field, width, height), flush=True)
			if state["film"]:
				state["film"].stdin.close()
			state["size"] = (width, height)
			# A mode of half the dots, or of half the lines, goes at twice them.
			wide, high = width * (1 if width > 352 else 2), height * (1 if height > 256 else 2)
			parts.append("%s.%d.mkv" % (out, len(parts)))
			state["film"] = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr0", "-s", "%dx%d" % (width, height),
			    "-r", "60000/1001", "-i", "-", "-vf", "scale=%d:%d:flags=neighbor,pad=%d:%d:-1:-1" % (wide, high, *SIZE), "-c:v", "libx264rgb",
			    "-qp", "0", "-preset", "ultrafast", parts[-1]], stdin=subprocess.PIPE, creationflags=subprocess.IDLE_PRIORITY_CLASS)
			films.append(state["film"])
		rows = c.string_at(data, pitch * height)
		dots = b"".join(rows[y * pitch:y * pitch + width * 4] for y in range(height))
		state["film"].stdin.write(dots)
		if field in stills:
			subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "bgr0", "-s", "%dx%d" % (width, height), "-i", "-",
			    "%s-%05d.png" % (os.path.splitext(out)[0], field)], input=dots, check=True)

	def sounds(data, frames):
		if first <= state["field"] < last:
			sound.writeframes(c.string_at(data, frames * 4))
		return frames

	kinds = {"environment": (c.c_bool, c.c_uint, c.c_void_p), "video_refresh": (None, c.c_void_p, c.c_uint, c.c_uint, c.c_size_t),
	    "audio_sample": (None, c.c_int16, c.c_int16), "audio_sample_batch": (c.c_size_t, c.c_void_p, c.c_size_t), "input_poll": (None,),
	    "input_state": (c.c_int16, c.c_uint, c.c_uint, c.c_uint, c.c_uint)}
	calls = {"environment": environment, "video_refresh": video, "audio_sample": lambda a, b: None, "audio_sample_batch": sounds,
	    "input_poll": lambda: None, "input_state": lambda port, device, index, which: int(port == 0 and which in state["held"])}
	kept = {name: c.CFUNCTYPE(*kinds[name])(call) for name, call in calls.items()}
	for name, call in kept.items():
		getattr(core, "retro_set_" + name)(call)
	core.retro_init()
	core.retro_load_game.restype = c.c_bool
	game = Game(DISC.encode(), None, 0, None)
	if not core.retro_load_game(c.byref(game)):
		raise SystemExit("the core didn't take " + DISC)
	for field in range(last):
		state["field"] = field
		if field in moves:
			state["held"] = {BUTTONS[letter] for letter in moves[field]}
		core.retro_run()
		if field % 1000 == 0:
			print("field", field, flush=True)
	state["film"].stdin.close()
	if any(film.wait() for film in films):
		raise SystemExit("ffmpeg failed")
	sound.close()
	with open(out + ".txt", "w") as file:
		file.writelines("file '%s'\n" % os.path.abspath(part).replace("\\", "/") for part in parts)
	subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-safe", "0", "-i", out + ".txt", "-i", out + ".wav", "-c:v", "copy", "-c:a",
	    "pcm_s16le", out], check=True)
	for name in parts + [out + ".txt", out + ".wav"]:
		os.remove(name)
	shutil.rmtree(system)
	print(out, "fields", first, "to", last)


main()
