/*
 * Name:         lto_make.cs
 * Description:  GCC starts the program named by MAKE by itself, so it has to be an .exe: this one only calls lto_make.py. tools/disc.sh
 *               compiles it with Windows' own csc the first time.
 * Version:      0.1.1
 * Created:      26-12-2026
 * Modified:     31-12-2026 (0.1.1: Python by its launcher, and lto_make.py by the folder this is in, out/lto)
 * Author:       Sebastian Toyos
 */
using System; using System.Diagnostics; using System.Linq;
class M { static int Main(string[] a) {
	var script = System.IO.Path.GetFullPath(AppDomain.CurrentDomain.BaseDirectory + "..\\..\\tools\\lto_make.py");
	var s = new ProcessStartInfo("py.exe", "-3.14t \"" + script + "\" " + string.Join(" ", a.Select(x => "\"" + x + "\"")));
	s.UseShellExecute = false; var p = Process.Start(s); p.WaitForExit(); return p.ExitCode; } }
