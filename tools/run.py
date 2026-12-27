"""
	Name:         run.py
	Description:  Runs the measuring disc in the headless emulator, by Sonic 2's helper: a picture and what it sent.
	              Usage: py -3.14t run.py <frames> <out base> [option of the emulator's...]
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import os
import sys
import time

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(HERE, "../sonic2-saturn/saturn/tools/check"))
import emulator

start = time.time()
base = os.path.join(HERE, "out", sys.argv[2])
print(emulator.run(os.path.join(HERE, "build", "measure.cue"), base, int(sys.argv[1]), [], sys.argv[3:]))
print("%.0f s" % (time.time() - start))
