# Name:         png.py
# Description:  The test's pictures (PPM) made into PNG: py -3.14t tests/ui/png.py <folder>.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
import glob
import os
import sys

from PIL import Image

for name in glob.glob(os.path.join(sys.argv[1], "*.ppm")):
	Image.open(name).save(name[:-4] + ".png")
	os.remove(name)
