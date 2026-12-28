"""
	Name:         drive.py
	Description:  Plays a disc in the emulator by steps, with its picture where it is asked for, and goes on later from where it stopped:
	              py -3.14t tools/drive.py <from> <to> <step>...
	              <from> and <to> are names of states in out/drive, or - for the power on and for none. The steps: r100 runs 100 frames,
	              p:LA holds left and A (padrun.py's letters; p: lets go), t:A presses A for 8 frames and lets go for 8, k100 runs until the
	              game's tick 100, f:file has the k steps after it press what the file's `pad` lines say (the PC's bot writes them), z
	              turns the console off and on with its saved games, m:full, m:blank and m:damage change its backup memory (backup.py), s:name takes the picture out/drive/name.png, w:name keeps a
	              state and l:name goes back to it. What the disc says goes to <to>.txt (play.txt with
	              none), out of the memory (logic/saturn.c's play_log). B is the build's folder (build-pad), CART the emulator's cartridge
	              (ram-4m; none, ram-1m). The buttons with their frames go to <to>.pads, as
	              padrun.py takes them.
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""
import json
import os
import re
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(HERE, "../sonic2-saturn/saturn/tools/check"))
sys.path.insert(0, os.path.join(HERE, "tools"))
import backup
import emulator

NAMES = {"U": "up", "D": "down", "L": "left", "R": "right", "S": "start", "Q": "l", "W": "r", **{c: c.lower() for c in "ABCXYZ"}}
OUT = os.path.join(HERE, "out", "drive")
# logic/platform.h's bits by these letters.
WORDS = {"UP": "U", "DOWN": "D", "LEFT": "L", "RIGHT": "R", "START": "S", "L": "Q", "R": "W"}
with open(os.path.join(HERE, "logic", "platform.h")) as header:
	BITS = {WORDS.get(name, name): int(bit, 0) for name, bit in re.findall(r"#define PLATFORM_PAD_(\w+)\s+(\w+)", header.read())
	    if WORDS.get(name, name) in NAMES}
TAP = 8
CART = os.environ.get("CART", "ram-4m")


def place(name, kind):
	return os.path.join(OUT, name + kind).replace("\\", "/")


def fresh(path):
	if os.path.exists(path):
		os.remove(path)
	return path


def symbols(path):
	"""The addresses of an ELF's names, big-endian and of 32 bits."""
	with open(path, "rb") as file:
		data = file.read()
	start, = struct.unpack_from(">I", data, 32)
	size, count = struct.unpack_from(">2H", data, 46)
	heads = [struct.unpack_from(">10I", data, start + i * size) for i in range(count)]
	found = {}
	for head in heads:
		if head[1] != 2:
			continue
		names = heads[head[6]][4]
		for at in range(head[4], head[4] + head[5], 16):
			name, value = struct.unpack_from(">2I", data, at)
			found[data[names + name:data.index(b"\0", names + name)].decode()] = value
	return found


def main():
	start, stop, steps = sys.argv[1], sys.argv[2], sys.argv[3:]
	os.makedirs(OUT, exist_ok=True)
	emulator.room()
	process = subprocess.Popen([emulator.EMULATOR, "--mcp", "--bios", emulator.BIOS, "--cart", CART], stdin=subprocess.PIPE,
	    stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True, encoding="utf-8", errors="replace", creationflags=subprocess.IDLE_PRIORITY_CLASS)
	number = 0

	def call(method, params):
		nonlocal number
		number += 1
		process.stdin.write(json.dumps({"jsonrpc": "2.0", "id": number, "method": method, "params": params}) + "\n")
		process.stdin.flush()
		return json.loads(process.stdout.readline())

	def tool(name, **arguments):
		answer = call("tools/call", {"name": name, "arguments": arguments})
		if "error" in answer or answer["result"].get("isError"):
			raise SystemExit("%s: %s" % (name, str(answer)[:600]))
		return answer["result"]["content"][0].get("text", "")

	call("initialize", {"protocolVersion": "2024-11-05", "capabilities": {}, "clientInfo": {"name": "drive", "version": "0.1.0"}})
	process.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
	frame, pads, script = 0, [], []

	def power():
		tool("load", disc=os.path.join(HERE, os.environ.get("B", "build-pad"), os.environ.get("DISC", "play") + ".cue"), cart=CART)

	power()
	elf = symbols(os.path.join(HERE, os.environ.get("B", "build-pad"), os.environ.get("DISC", "play") + ".elf"))
	# The disc to play has none of the three: only what goes by frames (r, t, p, s, w) works with it.
	says = "_play_log" in elf
	log, count, tick, room = elf.get("_play_log", 0), elf.get("_play_log_count", 0), elf.get("_play_tick", 0), 0x2000
	text = open(place(stop if stop != "-" else "play", ".txt"), "w", newline="\n")
	told = 0

	def read(address, length):
		return bytes.fromhex(json.loads(tool("read_memory", address="%08X" % address, length=length))["hex"])

	def number_at(address):
		return struct.unpack(">I", read(address, 4))[0]

	def listen():
		nonlocal told
		if not says:
			return
		said = number_at(count)
		# Before the program starts the memory is anything.
		if said == told or said < told or said > 1 << 20:
			return
		ring = read(log, room)
		text.write("".join(chr(ring[i % room]) for i in range(max(told, said - room), said)))
		text.flush()
		told = said

	def back(name):
		nonlocal frame, pads, told
		tool("load_state", file=place(name, ".state"))
		with open(place(name, ".pads")) as file:
			frame, pads, told = json.load(file)

	def keep(name):
		tool("save_state", file=fresh(place(name, ".state")))
		with open(place(name, ".pads"), "w") as file:
			json.dump([frame, pads, told], file)

	if start != "-":
		back(start)

	def hold(buttons):
		tool("input", port=1, kind="pad", pressed=[NAMES[c] for c in buttons])
		pads.append("%d:%s" % (frame, buttons))

	def run(frames):
		nonlocal frame
		while frames > 0:
			part = min(frames, 300)
			tool("run", frames=part)
			frame += part
			frames -= part
			listen()

	def tick_run(until):
		"""Until the game's tick, by a frame at a time near it: a tick is three frames. What script says is pressed on the way."""
		if not says:
			raise SystemExit("this disc says no tick: build it with -DPLAY_SAY=ON")
		last = frame + 6000
		while True:
			now = number_at(tick)
			while script and script[0][0] <= now + 1:
				hold(script.pop(0)[1])
			if now >= until:
				return
			if frame >= last:
				# The rest would be run on a game that stopped.
				tool("screenshot", file=fresh(place("stopped", ".png")))
				raise SystemExit("tick %d wanted, %d at frame %d: out/drive/stopped.png" % (until, now, frame))
			run(max(1, min(60, (min([until] + [at - 1 for at, _ in script[:1]]) - now) * 2)))

	def kept():
		"""The console off and on again, with its battery."""
		nonlocal told
		saved = [read(0x180000 + at, 0x4000) for at in range(0, 0x10000, 0x4000)]
		power()
		for i, part in enumerate(saved):
			tool("write_memory", address="%08X" % (0x180000 + i * 0x4000), hex=part.hex())
		told = 0
		hold("")

	if start == "-":
		hold("")
	for step in steps:
		if step[0] == "r":
			run(int(step[1:]))
		elif step[0] == "k":
			tick_run(int(step[1:]))
		elif step[:2] == "f:":
			with open(step[2:]) as file:
				script = [(int(at), "".join(c for c, bit in BITS.items() if int(bits, 16) & bit)) for _, at, bits in
				    (line.split() for line in file if line.startswith("pad "))]
		elif step == "z":
			kept()
		elif step[:2] == "m:":
			memory = b"".join(read(0x180000 + at, 0x4000) for at in range(0, 0x10000, 0x4000))
			for i, byte in enumerate(backup.made(memory[1::2], step[2:])):
				if byte != memory[i * 2 + 1]:
					tool("write_memory", address="%08X" % (0x180001 + i * 2), hex="%02x" % byte)
		elif step[:2] == "p:":
			hold(step[2:])
		elif step[:2] == "t:":
			hold(step[2:])
			run(TAP)
			hold("")
			run(TAP)
		elif step[:2] == "s:":
			tool("screenshot", file=fresh(place(step[2:], ".png")))
			print("%s at frame %d, tick %d" % (step[2:], frame, number_at(tick) if says else 0), flush=True)
		elif step[:2] == "w:":
			keep(step[2:])
		elif step[:2] == "l:":
			back(step[2:])
			text.write("\n== back to %s\n" % step[2:])
		else:
			raise SystemExit("no step: " + step)
	print("frame %d; %s" % (frame, tool("status")[:300]))
	if stop != "-":
		keep(stop)
	process.stdin.close()
	process.wait(60)


main()
