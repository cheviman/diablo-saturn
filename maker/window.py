# Name:         window.py
# Description:  The disc maker's window: the player's spawn.mpq, dropped on it or chosen, the folder, and tools/make_disc.py run out of sight, with
#               how it goes in a bar. In English or Spanish, by the system. "Diablo Saturn.exe" (launcher.c) starts it.
#               window.py [spawn.mpq] [--out <folder>] [--lang en or es] [--go], which begins by itself and closes at the end
# Version:      0.1.0
# Created:      31-12-2026
# Author:       Sebastian Toyos
import argparse
import json
import os
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
import tkinter
import webbrowser
from tkinter import filedialog, messagebox, ttk

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "../tools"))
sys.dont_write_bytecode = True
import maker_texts

TITLE = "Diablo Saturn"
# Where DevilutionX's project gives the shareware's file. Nothing here downloads it.
PAGE = "https://github.com/diasurgical/devilutionx-assets/releases/tag/v5"
MPQ = "spawn.mpq"
MAKE = os.path.join(HERE, "../tools/make_disc.py")
CODE_TOLD = 3		# launcher.c's: it failed, and the window has said so
EVERY = 60			# milliseconds between two looks at what came
BACK, FRONT, DIM, RED, GOLD, FIELD = "#14100e", "#e8dcc4", "#a39780", "#ff7a5c", "#d9a441", "#241c18"
WIDTH = 620			# of a paragraph, in dots of 96 to the inch

# winuser.h's.
WM_DROPFILES, GWLP_WNDPROC = 0x233, -4


def drops_take(window, take):
	"""What Explorer drops on the window, to take(path), called from its messages: it may not touch the window."""
	import ctypes
	from ctypes import wintypes
	user, shell = ctypes.WinDLL("user32"), ctypes.WinDLL("shell32")
	procedure = ctypes.WINFUNCTYPE(ctypes.c_ssize_t, wintypes.HWND, wintypes.UINT, ctypes.c_size_t, ctypes.c_ssize_t)
	user.SetWindowLongPtrW.argtypes, user.SetWindowLongPtrW.restype = [wintypes.HWND, ctypes.c_int, ctypes.c_void_p], ctypes.c_void_p
	user.CallWindowProcW.argtypes = [ctypes.c_void_p, wintypes.HWND, wintypes.UINT, ctypes.c_size_t, ctypes.c_ssize_t]
	user.CallWindowProcW.restype = ctypes.c_ssize_t
	shell.DragAcceptFiles.argtypes = [wintypes.HWND, wintypes.BOOL]
	shell.DragQueryFileW.argtypes = [ctypes.c_void_p, wintypes.UINT, wintypes.LPWSTR, wintypes.UINT]
	shell.DragFinish.argtypes = [ctypes.c_void_p]
	handle = int(window.frame(), 16)

	def message(hwnd, number, drop, more):
		if number != WM_DROPFILES:
			return user.CallWindowProcW(before, hwnd, number, drop, more)
		path = ctypes.create_unicode_buffer(shell.DragQueryFileW(drop, 0, None, 0) + 1)
		shell.DragQueryFileW(drop, 0, path, len(path))
		shell.DragFinish(drop)
		take(path.value)
		return 0

	kept = procedure(message)
	before = user.SetWindowLongPtrW(handle, GWLP_WNDPROC, ctypes.cast(kept, ctypes.c_void_p))
	shell.DragAcceptFiles(handle, True)
	return kept


def disc_icon(window, size=32):
	"""A disc, drawn: the window's icon."""
	icon, half = tkinter.PhotoImage(master=window, width=size, height=size), size / 2
	for y in range(size):
		for x in range(size):
			far = ((x + .5 - half) ** 2 + (y + .5 - half) ** 2) ** .5
			if 3 < far < half:
				icon.put("#8c2a16" if far < 7 else GOLD if far < half - 2 else "#6b4d1c", (x, y))
	return icon


class Maker:
	def __init__(self, window, args):
		self.window, self.args, self.say = window, args, maker_texts.texts(args.lang)
		self.came, self.process, self.work, self.made, self.code = queue.SimpleQueue(), None, None, None, 0
		beside = os.environ.get("DIABLO_SATURN_HERE") or os.getcwd()
		self.mpq = os.path.abspath(args.mpq) if args.mpq else os.path.join(beside, MPQ) if os.path.isfile(os.path.join(beside, MPQ)) else ""
		self.out = os.path.abspath(args.out) if args.out else beside
		self.build()
		self.show()
		self.look()
		if args.go:
			window.after(EVERY, self.start)

	def build(self):
		window, say = self.window, self.say
		dots = window.winfo_fpixels("1i") / 96
		window.title(TITLE)
		window.configure(background=BACK)
		window.resizable(False, False)
		style = ttk.Style(window)
		style.theme_use("clam")
		style.configure(".", background=BACK, foreground=FRONT, font=("Segoe UI", 10))
		style.configure("Dim.TLabel", foreground=DIM)
		style.configure("Title.TLabel", foreground=GOLD, font=("Georgia", 24))
		style.configure("Path.TLabel", background=FIELD, padding=8)
		style.configure("TButton", background="#3a2c22", foreground=FRONT, bordercolor="#5a4636", lightcolor="#5a4636", darkcolor="#5a4636", focuscolor=GOLD, padding=7)
		style.map("TButton", background=[("disabled", FIELD), ("active", "#574232")], foreground=[("disabled", "#6f6555")])
		style.configure("Make.TButton", background="#8c2a16", bordercolor="#b8452c", lightcolor="#b8452c", darkcolor="#b8452c", font=("Segoe UI Semibold", 11), padding=9)
		style.map("Make.TButton", background=[("disabled", FIELD), ("active", "#ad3a22")])
		style.configure("TProgressbar", background=GOLD, troughcolor=FIELD, bordercolor=FIELD, lightcolor=GOLD, darkcolor=GOLD)
		page = ttk.Frame(window, padding=round(24 * dots))
		page.grid()
		wide = round(WIDTH * dots)
		page.columnconfigure(0, minsize=wide - round(150 * dots))
		page.columnconfigure(1, minsize=round(150 * dots))
		gap = round(6 * dots)

		def label(row, text="", style="TLabel", span=2, above=0, **more):
			made = ttk.Label(page, text=text, style=style, wraplength=wide, **more)
			made.grid(row=row, column=0, columnspan=span, sticky="ew", pady=(above, gap))
			return made

		def button(row, column, text, does, style="TButton", span=1, above=0):
			made = ttk.Button(page, text=text, command=does, style=style)
			made.grid(row=row, column=column, columnspan=span, sticky="nsew", padx=(gap if column else 0, 0), pady=(above, gap))
			return made

		label(0, TITLE, "Title.TLabel")
		label(1, say["about"], "Dim.TLabel")
		label(2, say["file"], above=3 * gap)
		self.mpq_label = label(3, style="Path.TLabel", span=1)
		self.buttons = [button(3, 1, say["choose"], self.mpq_choose)]
		button(4, 0, say["page"], lambda: webbrowser.open(PAGE), span=2)
		label(5, say["folder"], above=2 * gap)
		self.out_label = label(6, style="Path.TLabel", span=1)
		self.buttons.append(button(6, 1, say["choose"], self.out_choose))
		self.make = button(7, 0, say["make"], self.start, "Make.TButton", 2, 3 * gap)
		self.bar = ttk.Progressbar(page, maximum=1)
		self.bar.grid(row=8, column=0, columnspan=2, sticky="ew", pady=gap)
		self.status = label(9, anchor="nw")
		self.more = label(10, style="Dim.TLabel", anchor="nw")
		# Room for the longest of what they say, so that the window doesn't change its size: two lines and four.
		for row, lines in ((9, 2), (10, 4)):
			page.rowconfigure(row, minsize=round(lines * 20 * dots))
			(self.status if row == 9 else self.more).grid(sticky="new")
		self.icon = disc_icon(window)
		window.iconphoto(True, self.icon)
		window.protocol("WM_DELETE_WINDOW", self.close)
		window.bind("<Return>", lambda _: self.start())
		window.update()
		if sys.platform == "win32":
			self.kept = drops_take(window, lambda path: self.came.put({"drop": path}))

	def show(self):
		def short(path):
			return path if len(path) < 62 else "..." + path[-58:]
		self.mpq_label.configure(text=short(self.mpq) or "-")
		self.out_label.configure(text=short(os.path.join(self.out, "Diablo")))
		free = self.process is None
		for one in self.buttons:
			one.state(["!disabled" if free else "disabled"])
		self.make.state(["!disabled" if free and self.mpq else "disabled"])
		self.make.configure(text=self.say["make" if free else "making"])
		if free and not self.mpq:
			self.tell(self.say["drop"], self.say["yours"])

	def tell(self, text, more="", colour=FRONT):
		self.status.configure(text=text, foreground=colour)
		self.more.configure(text=more)

	def mpq_take(self, path):
		if path and self.process is None:
			self.mpq = os.path.abspath(path)
			self.tell("")
			self.bar.configure(value=0)
			self.show()

	def mpq_choose(self):
		self.mpq_take(filedialog.askopenfilename(parent=self.window, title=self.say["file"], filetypes=[(MPQ, "*.mpq"), ("*", "*")]))

	def out_choose(self):
		path = filedialog.askdirectory(parent=self.window, title=self.say["folder"], initialdir=self.out)
		if path:
			self.out = os.path.abspath(path)
			self.show()

	def start(self):
		if self.process or not self.mpq:
			return
		self.made = None
		# A temporary folder of the run's own: what a run that is stopped leaves goes with it.
		self.work = tempfile.mkdtemp(prefix="diablo-saturn-")
		python = os.path.join(os.path.dirname(sys.executable), os.path.basename(sys.executable).replace("pythonw", "python"))
		self.process = subprocess.Popen([python, "-u", MAKE, self.mpq, self.out, "--lines"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
			stdin=subprocess.DEVNULL, env={**os.environ, "TMP": self.work, "TEMP": self.work, "TMPDIR": self.work}, encoding="utf-8", errors="replace",
			creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
		threading.Thread(target=self.listen, args=(self.process,), daemon=True).start()
		self.tell(self.say["check"])
		self.show()

	def listen(self, process):
		other = ""
		for line in process.stdout:
			try:
				self.came.put(json.loads(line))
			except ValueError:
				other = line.strip() or other
		self.came.put({"end": process.wait(), "last": other})

	def look(self):
		while not self.came.empty():
			self.take(self.came.get())
		self.window.after(EVERY, self.look)

	def take(self, came):
		say = self.say
		if "drop" in came:
			self.mpq_take(came["drop"])
		elif "step" in came:
			self.bar.configure(value=came["share"])
			self.tell("%d%%  %s" % (100 * came["share"], say[came["step"]]))
		elif "made" in came:
			self.made = came["made"]
		elif "wrong" in came:
			self.made = None
			self.code = CODE_TOLD
			self.wrong = say["wrong"][came["wrong"]].format(came["detail"])
		elif "end" in came:
			shutil.rmtree(self.work, ignore_errors=True)
			self.process = None
			if self.made:
				self.code = 0
				self.tell(say["made"].format(self.made), say["next"] + "\n" + say["yours"], GOLD)
				if sys.platform == "win32" and not self.args.go:
					# With the bar at the end it can only be the folder, never a program of that name beside it.
					os.startfile(os.path.join(self.made, ""))
			else:
				self.code = CODE_TOLD
				self.bar.configure(value=0)
				self.tell(getattr(self, "wrong", "") or say["wrong"]["failed"].format(came["last"]), colour=RED)
				self.wrong = ""
			self.show()
			if self.args.go:
				self.window.after(1500, self.window.destroy)

	def close(self):
		if self.process:
			if not messagebox.askyesno(TITLE, self.say["stop"], parent=self.window):
				return
			self.process.kill()
			self.process.wait()
			shutil.rmtree(self.work, ignore_errors=True)
		self.window.destroy()


def main():
	parser = argparse.ArgumentParser()
	parser.add_argument("mpq", nargs="?")
	parser.add_argument("--out")
	parser.add_argument("--lang", choices=("en", "es"))
	parser.add_argument("--go", action="store_true")
	args = parser.parse_args()
	if sys.platform == "win32":
		import ctypes
		ctypes.windll.shcore.SetProcessDpiAwareness(1)
	window = tkinter.Tk()
	maker = Maker(window, args)
	window.mainloop()
	return maker.code


if __name__ == "__main__":
	sys.exit(main())
