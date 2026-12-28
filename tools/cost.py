"""
	Name:         cost.py
	Description:  What discs cost the emulator: its own processor time over the same 600 frames in the town, the discs in turns:
	              py -3.14t -u tools/cost.py <passes> <name>=<disc.cue> <name>=<disc.cue>...
	              Each one with the picture composed, as it is when played, and without. A sum of all its threads, so it says which disc
	              costs less and not the pictures a second that the player gets.
	Version:      0.1.0
	Created:      28-12-2026
	Author:       Sebastian Toyos
"""
import base64
import ctypes
import json
import os
import subprocess
import sys
from ctypes import wintypes

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(HERE, "../sonic2-saturn/saturn/tools/check"))
import emulator

OUT = os.path.join(HERE, "out", "cost").replace("\\", "/")
# The title has come up by TITLE; START there and START at the splash's end, and the hero stands in the town by the last.
TITLE = 1500
AFTER = (892, 1622)
FRAMES = 600
QUIET = {"stdout": subprocess.DEVNULL, "stderr": subprocess.DEVNULL, "creationflags": subprocess.BELOW_NORMAL_PRIORITY_CLASS}


def town(name, cue):
	"""Plays the disc to the town and keeps the machine there: the state and its frame."""
	state = "%s/%s.state" % (OUT, name)
	p = subprocess.Popen([emulator.EMULATOR, "--mcp", "--bios", emulator.BIOS, "--cart", "ram-4m"],
	    stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8", errors="replace", **{k: v for k, v in QUIET.items() if k != "stdout"})
	sent = 0

	def call(method, params):
		nonlocal sent
		sent += 1
		p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": sent, "method": method, "params": params}) + "\n")
		p.stdin.flush()
		answer = json.loads(p.stdout.readline())
		if "error" in answer or answer["result"].get("isError"):
			raise SystemExit("%s: %s" % (method, str(answer)[:400]))
		return answer["result"]

	def tool(tool_name, **arguments):
		return call("tools/call", {"name": tool_name, "arguments": arguments})

	call("initialize", {"protocolVersion": "2024-11-05", "capabilities": {}, "clientInfo": {"name": "cost", "version": "0.1.0"}})
	p.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n')
	tool("load", disc=cue, cart="ram-4m")
	tool("run", frames=TITLE)
	for more in AFTER:
		tool("input", port=1, kind="pad", pressed=["start"])
		tool("run", frames=8)
		tool("input", port=1, kind="pad", pressed=[])
		tool("run", frames=more)
	if os.path.exists(state):
		os.remove(state)
	tool("save_state", file=state)
	picture = [c["data"] for c in tool("screenshot")["content"] if c["type"] == "image"]
	with open("%s/%s.png" % (OUT, name), "wb") as f:
		f.write(base64.b64decode(picture[0]))
	p.stdin.close()
	p.wait()
	return state, TITLE + sum(8 + more for more in AFTER)


def spent(cue, state, until, composed):
	"""The seconds of processor of a run from the state to that frame."""
	hashes = ["--frame-hashes", OUT + "/hashes.txt"] if composed else []
	p = subprocess.Popen([emulator.EMULATOR, cue, str(until), emulator.BIOS, "--cart", "ram-4m", "--load-state", state] + hashes, **QUIET)
	if p.wait() != 0:
		raise SystemExit("the emulator ended with %d on %s" % (p.returncode, cue))
	times = [wintypes.FILETIME() for _ in range(4)]
	ctypes.windll.kernel32.GetProcessTimes(wintypes.HANDLE(int(p._handle)), *[ctypes.byref(t) for t in times])
	return sum(t.dwHighDateTime << 32 | t.dwLowDateTime for t in times[2:]) / 1e7


def main():
	passes = int(sys.argv[1])
	discs = dict(pair.split("=", 1) for pair in sys.argv[2:])
	os.makedirs(OUT, exist_ok=True)
	emulator.room()
	at = {name: town(name, cue) for name, cue in discs.items()}
	got = {}
	for turn in range(passes):
		order = list(discs) if turn % 2 == 0 else list(discs)[::-1]
		for composed in (True, False):
			for name in order:
				state, frame = at[name]
				# A short run takes the start's own cost out.
				seconds = spent(discs[name], state, frame + 10 + FRAMES, composed) - spent(discs[name], state, frame + 10, composed)
				got.setdefault((name, composed), []).append(seconds)
				print("%d %s %s: %.2f s" % (turn, name, "composed" if composed else "without the picture", seconds), flush=True)
	for (name, composed), all_of in got.items():
		print("%s %s: median %.2f s, least %.2f s for %d frames" % (name, "composed" if composed else "without the picture",
		    sorted(all_of)[len(all_of) // 2], min(all_of), FRAMES))


main()
