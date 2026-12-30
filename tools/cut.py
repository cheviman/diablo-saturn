"""
	Name:         cut.py
	Description:  A post's video from film.py's films: py -3.14t tools/cut.py <out.mp4> <list>. Each line of the list is a take: the film, and
	              its first and last second there. 4:3, 1440 x 1080 at 59.94, with a short fade to black between takes, picture and
	              sound. The colours and the sound are the emulator's, untouched. A second file, <out>-720.mp4, is the lighter one.
	Version:      0.1.0
	Created:      30-12-2026
	Author:       Sebastian Toyos
"""
import subprocess
import sys

SCREEN = "640:448:32:16"	# the screen's place in film.py's 704 x 480
FADE = 0.25	# seconds, at each end of a take


def main():
	out = sys.argv[1]
	with open(sys.argv[2]) as file:
		takes = [line.split() for line in file if line.strip() and line[0] != "#"]
	inputs, graph, whole = [], [], 0.0
	for i, (film, first, last) in enumerate(takes):
		length = float(last) - float(first)
		whole += length
		inputs += ["-ss", first, "-t", "%.3f" % length, "-i", film]
		fades = "fade=in:st=0:d={0},fade=out:st={1:.3f}:d={0}".format(FADE, length - FADE)
		graph.append("[%d:v]fps=60000/1001,crop=%s,scale=1920:1344:flags=neighbor,scale=1440:1080:flags=area,setsar=1,%s,format=yuv420p[v%d]" % (i, SCREEN, fades, i))
		graph.append("[%d:a]aresample=48000,asetpts=PTS-STARTPTS,a%s,apad,atrim=0:%.3f[a%d]" % (i, fades.replace(",fade", ",afade"), length, i))
	graph.append("".join("[v%d][a%d]" % (i, i) for i in range(len(takes))) + "concat=n=%d:v=1:a=1[v][a]" % len(takes))
	# BT.709 is what the sites take a picture of this size to be.
	graph.append("[v]scale=out_color_matrix=bt709:out_range=tv,split[big][w];[w]scale=960:720:flags=area[small];[a]asplit[s1][s2]")
	code = ["-c:v", "libx264", "-preset", "medium", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-c:a", "aac",
	    "-b:a", "192k", "-movflags", "+faststart"]
	subprocess.run(["ffmpeg", "-y", "-loglevel", "error", *inputs, "-filter_complex", ";".join(graph), "-map", "[big]", "-map", "[s1]", "-crf", "17", *code, out,
	    "-map", "[small]", "-map", "[s2]", "-crf", "20", *code, out.replace(".mp4", "-720.mp4")], check=True, creationflags=getattr(subprocess, "IDLE_PRIORITY_CLASS", 0))
	print("%s: %d takes, %.1f s" % (out, len(takes), whole))


main()
