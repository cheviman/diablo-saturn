/**
 *    Name:         launcher.c
 *    Description:  "Diablo Saturn.exe": starts the disc maker's window (window.py) with the Python that comes in the folder program, beside it.
 *                  What is dropped on it goes to the window.
 *    Version:      0.1.0
 *    Created:      31-12-2026
 *    Author:       Sebastian Toyos
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wchar.h>

#define TITLE		L"Diablo Saturn"
#define PATH_MOST	2048
#define COMMAND_MOST	32768	/* CreateProcessW's own */
#define PYTHON		L"program\\python\\pythonw3.14t.exe"
#define WINDOW		L"program\\maker\\window.py"
/* window.py's own code for a disc that it couldn't make, which it has told: Python's own failures are 1 and 2. */
#define CODE_TOLD	3

static int is_there(const wchar_t *path)
{
	return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static int refuse(void)
{
	const int spanish = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_SPANISH;

	MessageBoxW(NULL, spanish ? L"Falta la carpeta program, o no se pudo usar. Descomprime el paquete entero en una carpeta y ábrelo desde ahí."
		: L"The folder program isn't here, or it couldn't be used. Unzip the whole package in a folder and open it from there.", TITLE, MB_ICONERROR);
	return 2;
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE before, PWSTR arguments, int show)
{
	static wchar_t here[PATH_MOST], python[PATH_MOST + 64], window[PATH_MOST + 64], command[COMMAND_MOST];
	STARTUPINFOW start = { sizeof(start) };
	PROCESS_INFORMATION process;
	DWORD code = 0;
	const DWORD length = GetModuleFileNameW(NULL, here, PATH_MOST);
	wchar_t *end = length && length < PATH_MOST ? wcsrchr(here, L'\\') : NULL;

	(void)instance;
	(void)before;
	(void)show;
	if (!end)
		return refuse();
	*end = L'\0';
	_snwprintf(python, PATH_MOST + 64, L"%s\\" PYTHON, here);
	_snwprintf(window, PATH_MOST + 64, L"%s\\" WINDOW, here);
	if (!is_there(python) || !is_there(window) || wcslen(arguments) + 2 * wcslen(here) + 256 > COMMAND_MOST)
		return refuse();
	_snwprintf(command, COMMAND_MOST, L"\"%s\" \"%s\" %s", python, window, arguments);
	/* Where the window looks for spawn.mpq and leaves the disc, until the player says another folder. */
	SetEnvironmentVariableW(L"DIABLO_SATURN_HERE", here);
	if (!CreateProcessW(python, command, NULL, NULL, FALSE, 0, NULL, here, &start, &process))
		return refuse();
	WaitForSingleObject(process.hProcess, INFINITE);
	GetExitCodeProcess(process.hProcess, &code);
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);
	return !code || code == CODE_TOLD ? (int)code : refuse();
}
