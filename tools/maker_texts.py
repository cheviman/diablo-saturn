# Name:         maker_texts.py
# Description:  What the disc maker says, in English and Spanish: tools/make_disc.py's lines and maker/window.py's.
# Version:      0.1.0
# Created:      31-12-2026
# Author:       Sebastian Toyos
import os
import sys

# Windows's primary language number for Spanish (winnt.h's LANG_SPANISH).
LANG_SPANISH = 0x0A

ENGLISH = {
	"about": "Diablo's shareware for the Sega Saturn: the disc, made on your computer",
	"file": "Diablo's shareware (spawn.mpq)",
	"folder": "Folder for the disc",
	"choose": "Choose...",
	"page": "Where to get spawn.mpq",
	"make": "Make the disc",
	"making": "Making the disc...",
	"drop": "Drop spawn.mpq on this window, or choose it.",
	"open": "Open the folder",
	"next": "Open Diablo.cue in an emulator, or copy the folder Diablo to SAROO/ISO. It needs the 4 MB RAM cartridge.",
	"yours": "The disc has Blizzard's data in it: it is yours alone, don't share it.",
	"stop": "The disc isn't made yet. Close and leave it?",
	"check": "checking spawn.mpq",
	"extract": "taking the files out",
	"pack": "making the pictures and the sound",
	"image": "writing the disc",
	"made": "The disc is made: {}",
	"seconds": "{:.0f} seconds",
	"wrong": {
		"missing": "There is no file {}",
		"isfolder": "{} is a folder: choose the file spawn.mpq in it",
		"fullgame": "This is the full game's file. The disc is made of the shareware's, spawn.mpq",
		"cut": "This spawn.mpq isn't whole: it has {} bytes of 25,448,219. Download it again",
		"other": "This isn't the shareware's spawn.mpq that the disc is made of (it has 25,448,219 bytes). Download it from DevilutionX's page",
		"kit": "The game's programs aren't here ({}). Unzip the whole package",
		"library": "Janus's disc writer isn't here and there is no C compiler to build it: {}",
		"python": "It needs Python 3.12 or later",
		"pillow": "It needs Pillow 12.1 or later: python -m pip install pillow",
		"room": "There is no room in {}: it takes 300 MB there",
		"write": "It can't write in {}. Choose another folder",
		"busy": "{} is open in another program (an emulator?). Close it, and make the disc again",
		"failed": "It failed: {}",
	},
}
SPANISH = {
	"about": "El shareware de Diablo para Sega Saturn: el disco, hecho en tu computadora",
	"file": "El shareware de Diablo (spawn.mpq)",
	"folder": "Carpeta para el disco",
	"choose": "Elegir...",
	"page": "Dónde bajar spawn.mpq",
	"make": "Hacer el disco",
	"making": "Haciendo el disco...",
	"drop": "Suelta spawn.mpq en esta ventana, o elígelo.",
	"open": "Abrir la carpeta",
	"next": "Abre Diablo.cue en un emulador, o copia la carpeta Diablo a SAROO/ISO. Necesita el cartucho RAM de 4 MB.",
	"yours": "El disco lleva los datos de Blizzard: es solo tuyo, no lo compartas.",
	"stop": "El disco no está hecho todavía. ¿Cerrar y dejarlo?",
	"check": "revisando spawn.mpq",
	"extract": "sacando los archivos",
	"pack": "haciendo las imágenes y el sonido",
	"image": "escribiendo el disco",
	"made": "El disco está hecho: {}",
	"seconds": "{:.0f} segundos",
	"wrong": {
		"missing": "No existe el archivo {}",
		"isfolder": "{} es una carpeta: elige el archivo spawn.mpq que está adentro",
		"fullgame": "Este es el archivo del juego completo. El disco se hace con el del shareware, spawn.mpq",
		"cut": "Este spawn.mpq no está entero: tiene {} bytes de 25.448.219. Bájalo otra vez",
		"other": "Este no es el spawn.mpq del shareware con el que se hace el disco (tiene 25.448.219 bytes). Bájalo de la página de DevilutionX",
		"kit": "Faltan los programas del juego ({}). Descomprime el paquete entero",
		"library": "Falta el que escribe el disco, de Janus, y no hay compilador de C para armarlo: {}",
		"python": "Necesita Python 3.12 o posterior",
		"pillow": "Necesita Pillow 12.1 o posterior: python -m pip install pillow",
		"room": "No hay lugar en {}: ocupa 300 MB ahí",
		"write": "No puede escribir en {}. Elige otra carpeta",
		"busy": "{} está abierto en otro programa (¿un emulador?). Ciérralo y haz el disco otra vez",
		"failed": "Falló: {}",
	},
}


def texts(language=None):
	"""By the system's language, or "en" or "es"."""
	if language is None:
		if sys.platform == "win32":
			import ctypes
			spanish = ctypes.windll.kernel32.GetUserDefaultUILanguage() & 0x3FF == LANG_SPANISH
		else:
			spanish = (os.environ.get("LC_ALL") or os.environ.get("LC_MESSAGES") or os.environ.get("LANG") or "").startswith("es")
		language = "es" if spanish else "en"
	return SPANISH if language == "es" else ENGLISH
