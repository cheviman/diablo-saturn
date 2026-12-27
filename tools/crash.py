import os, subprocess, sys, time
HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(HERE, "../sonic2-saturn/saturn/tools/check"))
import emulator
base = os.path.join(HERE, "out", sys.argv[2])
emulator.room()
start = time.time()
done = subprocess.run([emulator.EMULATOR, os.path.join(HERE, os.environ.get("B", "build"), os.environ.get("DISC", "measure") + ".cue"), sys.argv[1], emulator.BIOS, "--cart", "ram-4m",
	"--png", base + ".png", "--sci-out", base + ".sci", *sys.argv[3:]], capture_output=True, text=True, creationflags=subprocess.IDLE_PRIORITY_CLASS)
print("code %08X, %.0f s" % (done.returncode & 0xFFFFFFFF, time.time() - start))
print(done.stdout[-600:], done.stderr[-900:])
