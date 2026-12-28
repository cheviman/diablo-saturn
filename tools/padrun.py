"""
	Name:         padrun.py
	Description:  Runs the played disc with the emulator's pad pressed by a script, and compares its sums with the PC's: the disc says what it
	              read from the pad and at which tick, and the PC plays that same text.
	              py -3.14t tools/padrun.py <name> <frames> <script> [emulator options]
	              The script is "frame:buttons,frame:buttons": the buttons are held until the next one (U D L R A B C X Y Z S, W and Q the triggers), counted from
	              power on. An empty one lets go of all.
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import os
import sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(HERE, "../sonic2-saturn/saturn/tools/check"))
import emulator

name, frames, script = sys.argv[1], int(sys.argv[2]), sys.argv[3]
events = []
for step in script.split(","):
	frame, _, buttons = step.partition(":")
	events.append((int(frame), buttons))
text = emulator.run(os.path.join(HERE, os.environ.get("B", "build-pad"), "play.cue"), os.path.join(HERE, "out", name), frames, events, sys.argv[4:])
with open(os.path.join(HERE, "out", name + ".txt"), "w", newline="\n", encoding="utf-8") as f:
	f.write(text)
print("%d changes of the pad, %d sums" % (text.count("\npad "), text.count("\nsum ")))
