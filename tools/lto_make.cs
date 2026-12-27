/*
 * Name:         lto_make.cs
 * Description:  GCC starts the program named by MAKE by itself, so it has to be an .exe: this one only calls lto_make.py. tools/disc.sh
 *               compiles it with Windows' own csc the first time.
 * Version:      0.1.0
 * Created:      26-12-2026
 * Author:       Sebastian Toyos
 */
using System; using System.Diagnostics; using System.Linq;
class M { static int Main(string[] a) {
	var s = new ProcessStartInfo("C:\\Users\\sebas\\AppData\\Local\\Programs\\Python\\Python314\\python3.14t.exe", "D:\\vs-cheviman\\diablo-saturn\\tools\\lto_make.py " + string.Join(" ", a.Select(x => "\"" + x + "\"")));
	s.UseShellExecute = false; var p = Process.Start(s); p.WaitForExit(); return p.ExitCode; } }
