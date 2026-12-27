"""
	Name:         scitext.py
	Description:  A serial log of the emulator's (frame, CPU, cycle, byte) as the text that was sent: py -3.14t scitext.py <log>
	Version:      0.1.0
	Created:      26-12-2026
	Author:       Sebastian Toyos
"""

import sys

rows = [line.split() for line in open(sys.argv[1])]
print(bytes(int(row[3], 16) for row in rows if len(row) == 4).decode("latin-1").replace("\r", ""))
