"""
	Name:         mp3.py
	Description:  The shareware's sounds and music out of its MP3 files, in Python alone, and their change of sampling rate, for
	              tools/packsound.py.
	Version:      0.1.0
	Created:      31-12-2026
	Author:       Sebastian Toyos

	All the MP3 files of spawn.mpq are the same kind: MPEG-2 (ISO/IEC 13818-3), layer III, one channel, 22,050 Hz. That is what is decoded here,
	and any other is refused. A frame is one granule of 576 samples.

	pcm_resample() has the filter of FFmpeg's libswresample as it comes: a sinc under Kaiser's window (beta 9), 32 samples at the lower of the
	two rates, 0.97 of it let through, the ends mirrored. The sounds were made with it before, and this gives the same ones but for the
	rounding: tools/mp3_same.py measures it.
"""
import array
import functools
import math
import threading
from concurrent.futures import ThreadPoolExecutor
from math import sumprod

RATE = 22050
GRANULE, BANDS, BAND_LINES = 576, 32, 18
KBITS = (0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160)
SIDE_BYTES = 9
# A piece of the file decoded by itself begins this many granules before: one for the overlap, one for the filter bank's memory.
WARM = 2
PIECE = 128

# The scale factor bands' edges at 22,050 Hz (13818-3 table B.8).
LONG = (0, 6, 12, 18, 24, 30, 36, 44, 54, 66, 80, 96, 116, 140, 168, 200, 238, 284, 336, 396, 464, 522, 576)
SHORT = (0, 4, 8, 12, 18, 24, 32, 42, 56, 74, 100, 132, 174, 192)
PRETAB = (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 3, 3, 3, 2, 0)
# How many scale factors have each of the four lengths, by scalefac_compress: long blocks, short ones, mixed ones.
FACTORS = (((6, 5, 5, 5), (9, 9, 9, 9), (6, 9, 9, 9)), ((6, 5, 7, 3), (9, 9, 12, 6), (6, 9, 12, 6)), ((11, 10, 0, 0), (18, 18, 0, 0), (15, 18, 0, 0)))

# The Huffman tables (11172-3 table B.7): codes and lengths by x * side + y.
CODES = {
	1: ((1, 1, 1, 0), (1, 3, 2, 3)),
	2: ((1, 2, 1, 3, 1, 1, 3, 2, 0), (1, 3, 6, 3, 3, 5, 5, 5, 6)),
	3: ((3, 2, 1, 1, 1, 1, 3, 2, 0), (2, 2, 6, 3, 2, 5, 5, 5, 6)),
	5: ((1, 2, 6, 5, 3, 1, 4, 4, 7, 5, 7, 1, 6, 1, 1, 0), (1, 3, 6, 7, 3, 3, 6, 7, 6, 6, 7, 8, 7, 6, 7, 8)),
	6: ((7, 3, 5, 1, 6, 2, 3, 2, 5, 4, 4, 1, 3, 3, 2, 0), (3, 3, 5, 7, 3, 2, 4, 5, 4, 4, 5, 6, 6, 5, 6, 7)),
	7: ((1, 2, 10, 19, 16, 10, 3, 3, 7, 10, 5, 3, 11, 4, 13, 17, 8, 4, 12, 11, 18, 15, 11, 2, 7, 6, 9, 14, 3, 1, 6, 4, 5, 3, 2, 0),
		(1, 3, 6, 8, 8, 9, 3, 4, 6, 7, 7, 8, 6, 5, 7, 8, 8, 9, 7, 7, 8, 9, 9, 9, 7, 7, 8, 9, 9, 10, 8, 8, 9, 10, 10, 10)),
	8: ((3, 4, 6, 18, 12, 5, 5, 1, 2, 16, 9, 3, 7, 3, 5, 14, 7, 3, 19, 17, 15, 13, 10, 4, 13, 5, 8, 11, 5, 1, 12, 4, 4, 1, 1, 0),
		(2, 3, 6, 8, 8, 9, 3, 2, 4, 8, 8, 8, 6, 4, 6, 8, 8, 9, 8, 8, 8, 9, 9, 10, 8, 7, 8, 9, 10, 10, 9, 8, 9, 9, 11, 11)),
	9: ((7, 5, 9, 14, 15, 7, 6, 4, 5, 5, 6, 7, 7, 6, 8, 8, 8, 5, 15, 6, 9, 10, 5, 1, 11, 7, 9, 6, 4, 1, 14, 4, 6, 2, 6, 0),
		(3, 3, 5, 6, 8, 9, 3, 3, 4, 5, 6, 8, 4, 4, 5, 6, 7, 8, 6, 5, 6, 7, 7, 8, 7, 6, 7, 7, 8, 9, 8, 7, 8, 8, 9, 9)),
	10: ((1, 2, 10, 23, 35, 30, 12, 17, 3, 3, 8, 12, 18, 21, 12, 7, 11, 9, 15, 21, 32, 40, 19, 6, 14, 13, 22, 34, 46, 23, 18, 7, 20, 19, 33, 47,
		27, 22, 9, 3, 31, 22, 41, 26, 21, 20, 5, 3, 14, 13, 10, 11, 16, 6, 5, 1, 9, 8, 7, 8, 4, 4, 2, 0),
		(1, 3, 6, 8, 9, 9, 9, 10, 3, 4, 6, 7, 8, 9, 8, 8, 6, 6, 7, 8, 9, 10, 9, 9, 7, 7, 8, 9, 10, 10, 9, 10, 8, 8, 9, 10, 10, 10, 10, 10, 9, 9, 10,
		10, 11, 11, 10, 11, 8, 8, 9, 10, 10, 10, 11, 11, 9, 8, 9, 10, 10, 11, 11, 11)),
	11: ((3, 4, 10, 24, 34, 33, 21, 15, 5, 3, 4, 10, 32, 17, 11, 10, 11, 7, 13, 18, 30, 31, 20, 5, 25, 11, 19, 59, 27, 18, 12, 5, 35, 33, 31, 58,
		30, 16, 7, 5, 28, 26, 32, 19, 17, 15, 8, 14, 14, 12, 9, 13, 14, 9, 4, 1, 11, 4, 6, 6, 6, 3, 2, 0),
		(2, 3, 5, 7, 8, 9, 8, 9, 3, 3, 4, 6, 8, 8, 7, 8, 5, 5, 6, 7, 8, 9, 8, 8, 7, 6, 7, 9, 8, 10, 8, 9, 8, 8, 8, 9, 9, 10, 9, 10, 8, 8, 9, 10, 10,
		11, 10, 11, 8, 7, 7, 8, 9, 10, 10, 10, 8, 7, 8, 9, 10, 10, 10, 10)),
	12: ((9, 6, 16, 33, 41, 39, 38, 26, 7, 5, 6, 9, 23, 16, 26, 11, 17, 7, 11, 14, 21, 30, 10, 7, 17, 10, 15, 12, 18, 28, 14, 5, 32, 13, 22, 19, 18,
		16, 9, 5, 40, 17, 31, 29, 17, 13, 4, 2, 27, 12, 11, 15, 10, 7, 4, 1, 27, 12, 8, 12, 6, 3, 1, 0),
		(4, 3, 5, 7, 8, 9, 9, 9, 3, 3, 4, 5, 7, 7, 8, 8, 5, 4, 5, 6, 7, 8, 7, 8, 6, 5, 6, 6, 7, 8, 8, 8, 7, 6, 7, 7, 8, 8, 8, 9, 8, 7, 8, 8, 8, 9, 8,
		9, 8, 7, 7, 8, 8, 9, 9, 10, 9, 8, 8, 9, 9, 9, 9, 10)),
	13: ((1, 5, 14, 21, 34, 51, 46, 71, 42, 52, 68, 52, 67, 44, 43, 19, 3, 4, 12, 19, 31, 26, 44, 33, 31, 24, 32, 24, 31, 35, 22, 14, 15, 13, 23, 36,
		59, 49, 77, 65, 29, 40, 30, 40, 27, 33, 42, 16, 22, 20, 37, 61, 56, 79, 73, 64, 43, 76, 56, 37, 26, 31, 25, 14, 35, 16, 60, 57, 97, 75, 114,
		91, 54, 73, 55, 41, 48, 53, 23, 24, 58, 27, 50, 96, 76, 70, 93, 84, 77, 58, 79, 29, 74, 49, 41, 17, 47, 45, 78, 74, 115, 94, 90, 79, 69, 83,
		71, 50, 59, 38, 36, 15, 72, 34, 56, 95, 92, 85, 91, 90, 86, 73, 77, 65, 51, 44, 43, 42, 43, 20, 30, 44, 55, 78, 72, 87, 78, 61, 46, 54, 37,
		30, 20, 16, 53, 25, 41, 37, 44, 59, 54, 81, 66, 76, 57, 54, 37, 18, 39, 11, 35, 33, 31, 57, 42, 82, 72, 80, 47, 58, 55, 21, 22, 26, 38, 22,
		53, 25, 23, 38, 70, 60, 51, 36, 55, 26, 34, 23, 27, 14, 9, 7, 34, 32, 28, 39, 49, 75, 30, 52, 48, 40, 52, 28, 18, 17, 9, 5, 45, 21, 34, 64,
		56, 50, 49, 45, 31, 19, 12, 15, 10, 7, 6, 3, 48, 23, 20, 39, 36, 35, 53, 21, 16, 23, 13, 10, 6, 1, 4, 2, 16, 15, 17, 27, 25, 20, 29, 11, 17,
		12, 16, 8, 1, 1, 0, 1),
		(1, 4, 6, 7, 8, 9, 9, 10, 9, 10, 11, 11, 12, 12, 13, 13, 3, 4, 6, 7, 8, 8, 9, 9, 9, 9, 10, 10, 11, 12, 12, 12, 6, 6, 7, 8, 9, 9, 10, 10, 9, 10,
		10, 11, 11, 12, 13, 13, 7, 7, 8, 9, 9, 10, 10, 10, 10, 11, 11, 11, 11, 12, 13, 13, 8, 7, 9, 9, 10, 10, 11, 11, 10, 11, 11, 12, 12, 13, 13, 14,
		9, 8, 9, 10, 10, 10, 11, 11, 11, 11, 12, 11, 13, 13, 14, 14, 9, 9, 10, 10, 11, 11, 11, 11, 11, 12, 12, 12, 13, 13, 14, 14, 10, 9, 10, 11, 11,
		11, 12, 12, 12, 12, 13, 13, 13, 14, 16, 16, 9, 8, 9, 10, 10, 11, 11, 12, 12, 12, 12, 13, 13, 14, 15, 15, 10, 9, 10, 10, 11, 11, 11, 13, 12, 13,
		13, 14, 14, 14, 16, 15, 10, 10, 10, 11, 11, 12, 12, 13, 12, 13, 14, 13, 14, 15, 16, 17, 11, 10, 10, 11, 12, 12, 12, 12, 13, 13, 13, 14, 15, 15,
		15, 16, 11, 11, 11, 12, 12, 13, 12, 13, 14, 14, 15, 15, 15, 16, 16, 16, 12, 11, 12, 13, 13, 13, 14, 14, 14, 14, 14, 15, 16, 15, 16, 16, 13, 12,
		12, 13, 13, 13, 15, 14, 14, 17, 15, 15, 15, 17, 16, 16, 12, 12, 13, 14, 14, 14, 15, 14, 15, 15, 16, 16, 19, 18, 19, 16)),
	15: ((7, 12, 18, 53, 47, 76, 124, 108, 89, 123, 108, 119, 107, 81, 122, 63, 13, 5, 16, 27, 46, 36, 61, 51, 42, 70, 52, 83, 65, 41, 59, 36, 19, 17,
		15, 24, 41, 34, 59, 48, 40, 64, 50, 78, 62, 80, 56, 33, 29, 28, 25, 43, 39, 63, 55, 93, 76, 59, 93, 72, 54, 75, 50, 29, 52, 22, 42, 40, 67, 57,
		95, 79, 72, 57, 89, 69, 49, 66, 46, 27, 77, 37, 35, 66, 58, 52, 91, 74, 62, 48, 79, 63, 90, 62, 40, 38, 125, 32, 60, 56, 50, 92, 78, 65, 55, 87,
		71, 51, 73, 51, 70, 30, 109, 53, 49, 94, 88, 75, 66, 122, 91, 73, 56, 42, 64, 44, 21, 25, 90, 43, 41, 77, 73, 63, 56, 92, 77, 66, 47, 67, 48, 53,
		36, 20, 71, 34, 67, 60, 58, 49, 88, 76, 67, 106, 71, 54, 38, 39, 23, 15, 109, 53, 51, 47, 90, 82, 58, 57, 48, 72, 57, 41, 23, 27, 62, 9, 86, 42,
		40, 37, 70, 64, 52, 43, 70, 55, 42, 25, 29, 18, 11, 11, 118, 68, 30, 55, 50, 46, 74, 65, 49, 39, 24, 16, 22, 13, 14, 7, 91, 44, 39, 38, 34, 63,
		52, 45, 31, 52, 28, 19, 14, 8, 9, 3, 123, 60, 58, 53, 47, 43, 32, 22, 37, 24, 17, 12, 15, 10, 2, 1, 71, 37, 34, 30, 28, 20, 17, 26, 21, 16, 10,
		6, 8, 6, 2, 0),
		(3, 4, 5, 7, 7, 8, 9, 9, 9, 10, 10, 11, 11, 11, 12, 13, 4, 3, 5, 6, 7, 7, 8, 8, 8, 9, 9, 10, 10, 10, 11, 11, 5, 5, 5, 6, 7, 7, 8, 8, 8, 9, 9, 10,
		10, 11, 11, 11, 6, 6, 6, 7, 7, 8, 8, 9, 9, 9, 10, 10, 10, 11, 11, 11, 7, 6, 7, 7, 8, 8, 9, 9, 9, 9, 10, 10, 10, 11, 11, 11, 8, 7, 7, 8, 8, 8, 9,
		9, 9, 9, 10, 10, 11, 11, 11, 12, 9, 7, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 11, 11, 12, 12, 9, 8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 10, 11, 11, 11, 12, 9,
		8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 11, 11, 12, 12, 12, 9, 8, 9, 9, 9, 9, 10, 10, 10, 11, 11, 11, 11, 12, 12, 12, 10, 9, 9, 9, 10, 10, 10, 10, 10, 11,
		11, 11, 11, 12, 13, 12, 10, 9, 9, 9, 10, 10, 10, 10, 11, 11, 11, 11, 12, 12, 12, 13, 11, 10, 9, 10, 10, 10, 11, 11, 11, 11, 11, 11, 12, 12, 13, 13,
		11, 10, 10, 10, 10, 11, 11, 11, 11, 12, 12, 12, 12, 12, 13, 13, 12, 11, 11, 11, 11, 11, 11, 11, 12, 12, 12, 12, 13, 13, 12, 13, 12, 11, 11, 11, 11,
		11, 11, 12, 12, 12, 12, 12, 13, 13, 13, 13)),
	16: ((1, 5, 14, 44, 74, 63, 110, 93, 172, 149, 138, 242, 225, 195, 376, 17, 3, 4, 12, 20, 35, 62, 53, 47, 83, 75, 68, 119, 201, 107, 207, 9, 15, 13,
		23, 38, 67, 58, 103, 90, 161, 72, 127, 117, 110, 209, 206, 16, 45, 21, 39, 69, 64, 114, 99, 87, 158, 140, 252, 212, 199, 387, 365, 26, 75, 36, 68,
		65, 115, 101, 179, 164, 155, 264, 246, 226, 395, 382, 362, 9, 66, 30, 59, 56, 102, 185, 173, 265, 142, 253, 232, 400, 388, 378, 445, 16, 111, 54,
		52, 100, 184, 178, 160, 133, 257, 244, 228, 217, 385, 366, 715, 10, 98, 48, 91, 88, 165, 157, 148, 261, 248, 407, 397, 372, 380, 889, 884, 8, 85,
		84, 81, 159, 156, 143, 260, 249, 427, 401, 392, 383, 727, 713, 708, 7, 154, 76, 73, 141, 131, 256, 245, 426, 406, 394, 384, 735, 359, 710, 352, 11,
		139, 129, 67, 125, 247, 233, 229, 219, 393, 743, 737, 720, 885, 882, 439, 4, 243, 120, 118, 115, 227, 223, 396, 746, 742, 736, 721, 712, 706, 223,
		436, 6, 202, 224, 222, 218, 216, 389, 386, 381, 364, 888, 443, 707, 440, 437, 1728, 4, 747, 211, 210, 208, 370, 379, 734, 723, 714, 1735, 883, 877,
		876, 3459, 865, 2, 377, 369, 102, 187, 726, 722, 358, 711, 709, 866, 1734, 871, 3458, 870, 434, 0, 12, 10, 7, 11, 10, 17, 11, 9, 13, 12, 10, 7, 5, 3,
		1, 3),
		(1, 4, 6, 8, 9, 9, 10, 10, 11, 11, 11, 12, 12, 12, 13, 9, 3, 4, 6, 7, 8, 9, 9, 9, 10, 10, 10, 11, 12, 11, 12, 8, 6, 6, 7, 8, 9, 9, 10, 10, 11, 10, 11,
		11, 11, 12, 12, 9, 8, 7, 8, 9, 9, 10, 10, 10, 11, 11, 12, 12, 12, 13, 13, 10, 9, 8, 9, 9, 10, 10, 11, 11, 11, 12, 12, 12, 13, 13, 13, 9, 9, 8, 9, 9,
		10, 11, 11, 12, 11, 12, 12, 13, 13, 13, 14, 10, 10, 9, 9, 10, 11, 11, 11, 11, 12, 12, 12, 12, 13, 13, 14, 10, 10, 9, 10, 10, 11, 11, 11, 12, 12, 13,
		13, 13, 13, 15, 15, 10, 10, 10, 10, 11, 11, 11, 12, 12, 13, 13, 13, 13, 14, 14, 14, 10, 11, 10, 10, 11, 11, 12, 12, 13, 13, 13, 13, 14, 13, 14, 13,
		11, 11, 11, 10, 11, 12, 12, 12, 12, 13, 14, 14, 14, 15, 15, 14, 10, 12, 11, 11, 11, 12, 12, 13, 14, 14, 14, 14, 14, 14, 13, 14, 11, 12, 12, 12, 12,
		12, 13, 13, 13, 13, 15, 14, 14, 14, 14, 16, 11, 14, 12, 12, 12, 13, 13, 14, 14, 14, 16, 15, 15, 15, 17, 15, 11, 13, 13, 11, 12, 14, 14, 13, 14, 14,
		15, 16, 15, 17, 15, 14, 11, 9, 8, 8, 9, 9, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 8)),
	24: ((15, 13, 46, 80, 146, 262, 248, 434, 426, 669, 653, 649, 621, 517, 1032, 88, 14, 12, 21, 38, 71, 130, 122, 216, 209, 198, 327, 345, 319, 297, 279,
		42, 47, 22, 41, 74, 68, 128, 120, 221, 207, 194, 182, 340, 315, 295, 541, 18, 81, 39, 75, 70, 134, 125, 116, 220, 204, 190, 178, 325, 311, 293, 271,
		16, 147, 72, 69, 135, 127, 118, 112, 210, 200, 188, 352, 323, 306, 285, 540, 14, 263, 66, 129, 126, 119, 114, 214, 202, 192, 180, 341, 317, 301, 281,
		262, 12, 249, 123, 121, 117, 113, 215, 206, 195, 185, 347, 330, 308, 291, 272, 520, 10, 435, 115, 111, 109, 211, 203, 196, 187, 353, 332, 313, 298,
		283, 531, 381, 17, 427, 212, 208, 205, 201, 193, 186, 177, 169, 320, 303, 286, 268, 514, 377, 16, 335, 199, 197, 191, 189, 181, 174, 333, 321, 305,
		289, 275, 521, 379, 371, 11, 668, 184, 183, 179, 175, 344, 331, 314, 304, 290, 277, 530, 383, 373, 366, 10, 652, 346, 171, 168, 164, 318, 309, 299,
		287, 276, 263, 513, 375, 368, 362, 6, 648, 322, 316, 312, 307, 302, 292, 284, 269, 261, 512, 376, 370, 364, 359, 4, 620, 300, 296, 294, 288, 282, 273,
		266, 515, 380, 374, 369, 365, 361, 357, 2, 1033, 280, 278, 274, 267, 264, 259, 382, 378, 372, 367, 363, 360, 358, 356, 0, 43, 20, 19, 17, 15, 13, 11,
		9, 7, 6, 4, 7, 5, 3, 1, 3),
		(4, 4, 6, 7, 8, 9, 9, 10, 10, 11, 11, 11, 11, 11, 12, 9, 4, 4, 5, 6, 7, 8, 8, 9, 9, 9, 10, 10, 10, 10, 10, 8, 6, 5, 6, 7, 7, 8, 8, 9, 9, 9, 9, 10, 10,
		10, 11, 7, 7, 6, 7, 7, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 7, 8, 7, 7, 8, 8, 8, 8, 9, 9, 9, 10, 10, 10, 10, 11, 7, 9, 7, 8, 8, 8, 8, 9, 9, 9, 9, 10,
		10, 10, 10, 10, 7, 9, 8, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 10, 11, 7, 10, 8, 8, 8, 9, 9, 9, 9, 10, 10, 10, 10, 10, 11, 11, 8, 10, 9, 9, 9, 9, 9, 9,
		9, 9, 10, 10, 10, 10, 11, 11, 8, 10, 9, 9, 9, 9, 9, 9, 10, 10, 10, 10, 10, 11, 11, 11, 8, 11, 9, 9, 9, 9, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 8, 11,
		10, 9, 9, 9, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 8, 11, 10, 10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 8, 11, 10, 10, 10, 10, 10, 10, 10,
		11, 11, 11, 11, 11, 11, 11, 8, 12, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11, 8, 8, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 8, 8, 8, 8, 4)),
}
# The four values at once of the last part, by v w x y as bits.
QUADS = (((1, 5, 4, 5, 6, 5, 4, 4, 7, 3, 6, 0, 7, 2, 3, 1), (1, 4, 4, 5, 4, 6, 5, 6, 4, 5, 5, 6, 5, 6, 6, 6)), (tuple(range(15, -1, -1)), (4,) * 16))
# Bits that follow a 15, by table.
LINBITS = {**{16 + i: n for i, n in enumerate((1, 2, 3, 4, 6, 8, 10, 13))}, **{24 + i: n for i, n in enumerate((4, 5, 6, 7, 8, 9, 11, 13))}}
PEEK = 9

# The synthesis window's first half in 65,536ths (11172-3 table B.3); the other one is its mirror, negated but at the multiples of 64.
WINDOW = (0, -1, -1, -1, -1, -1, -1, -2, -2, -2, -2, -3, -3, -4, -4, -5, -5, -6, -7, -7, -8, -9, -10, -11, -13, -14, -16, -17, -19, -21, -24, -26,
	-29, -31, -35, -38, -41, -45, -49, -53, -58, -63, -68, -73, -79, -85, -91, -97, -104, -111, -117, -125, -132, -139, -147, -154, -161, -169, -176,
	-183, -190, -196, -202, -208, 213, 218, 222, 225, 227, 228, 228, 227, 224, 221, 215, 208, 200, 189, 177, 163, 146, 127, 106, 83, 57, 29, -2, -36,
	-72, -111, -153, -197, -244, -294, -347, -401, -459, -519, -581, -645, -711, -779, -848, -919, -991, -1064, -1137, -1210, -1283, -1356, -1428,
	-1498, -1567, -1634, -1698, -1759, -1817, -1870, -1919, -1962, -2001, -2032, -2057, -2075, -2085, -2087, -2080, -2063, 2037, 2000, 1952, 1893,
	1822, 1739, 1644, 1535, 1414, 1280, 1131, 970, 794, 605, 402, 185, -45, -288, -545, -814, -1095, -1388, -1692, -2006, -2330, -2663, -3004, -3351,
	-3705, -4063, -4425, -4788, -5153, -5517, -5879, -6237, -6589, -6935, -7271, -7597, -7910, -8209, -8491, -8755, -8998, -9219, -9416, -9585, -9727,
	-9838, -9916, -9959, -9966, -9935, -9863, -9750, -9592, -9389, -9139, -8840, -8492, -8092, -7640, -7134, 6574, 5959, 5288, 4561, 3776, 2935, 2037,
	1082, 70, -998, -2122, -3300, -4533, -5818, -7154, -8540, -9975, -11455, -12980, -14548, -16155, -17799, -19478, -21189, -22929, -24694, -26482,
	-28289, -30112, -31947, -33791, -35640, -37489, -39336, -41176, -43006, -44821, -46617, -48390, -50137, -51853, -53534, -55178, -56778, -58333,
	-59838, -61289, -62684, -64019, -65290, -66494, -67629, -68692, -69679, -70590, -71420, -72169, -72835, -73415, -73908, -74313, -74630, -74856,
	-74992, 75038)


def _table(codes, lengths):
	"""By the next PEEK bits: (symbol, length); the longer codes by (length, code)."""
	quick, longer = [None] * (1 << PEEK), {}
	if len(codes) != len(lengths) or sum(1 << 32 - n for n in lengths) > 1 << 32:
		raise ValueError("a Huffman table that isn't one")
	for symbol, (code, size) in enumerate(zip(codes, lengths)):
		if size > PEEK:
			longer[size, code] = symbol
			continue
		first = code << PEEK - size
		if any(quick[first:first + (1 << PEEK - size)]):
			raise ValueError("a Huffman table with two codes in one")
		quick[first:first + (1 << PEEK - size)] = [(symbol, size)] * (1 << PEEK - size)
	return quick, longer


def _tables():
	made = {}
	for number, (codes, lengths) in CODES.items():
		made[number] = (*_table(codes, lengths), round(len(codes) ** .5), 0)
	for number, bits in LINBITS.items():
		made[number] = (*made[16 if number < 24 else 24][:3], bits)
	return made


def _imdct():
	"""For each kind of block, the rows that give its 36 samples: the cosines by the window. The short one's are of 12, in their places."""
	pi = math.pi
	sine = [math.sin(pi / 36 * (i + .5)) for i in range(36)]
	small = [math.sin(pi / 12 * (i + .5)) for i in range(12)]
	windows = {0: sine, 1: sine[:18] + [1.] * 6 + small[6:] + [0.] * 6, 3: [0.] * 6 + small[:6] + [1.] * 6 + sine[18:]}
	rows = {kind: [[window[i] * math.cos(pi / 72 * (2 * i + 19) * (2 * k + 1)) for k in range(18)] for i in range(36)] for kind, window in windows.items()}
	short = [[small[i] * math.cos(pi / 24 * (2 * i + 7) * (2 * k + 1)) for k in range(6)] for i in range(12)]
	rows[2] = []
	for i in range(36):
		row = [0.] * 18
		for w in range(3):
			at = i - 6 - 6 * w
			if 0 <= at < 12:
				# The three windows' lines are one of each in turn.
				row[w::3] = short[at]
		rows[2].append(row)
	return rows


IMDCT = _imdct()
ALIAS = [(1 / math.sqrt(1 + c * c), c / math.sqrt(1 + c * c)) for c in (-.6, -.535, -.33, -.185, -.095, -.041, -.0142, -.0037)]
COSINES = [[math.cos(k * (2 * n + 1) * math.pi / 64) for n in range(32)] for k in range(32)]
_whole = [v / 65536 for v in WINDOW] + [(1 if i % 64 == 0 else -1) * WINDOW[i] / 65536 for i in range(255, 0, -1)]
WINDOWS = [[_whole[32 * i + j] for i in range(16)] for j in range(32)]


def _own(rows):
	return [[v + 0. for v in row] for row in rows]


class Tables:
	"""The tables in objects of one thread's own: without the GIL, threads that count the references of the same ones wait for each other,
	and ten were slower than one."""
	def __init__(self):
		self.huffman = _tables()
		self.quads = [_table(*one) for one in QUADS]
		self.powers = [n ** (4 / 3) for n in range(8207)]
		self.long, self.short, self.pretab = list(LONG), list(SHORT), list(PRETAB)
		self.imdct = {kind: _own(rows) for kind, rows in IMDCT.items()}
		self.zero = float("0")
		self.cosines, self.windows, self.alias = _own(COSINES), _own(WINDOWS), _own(ALIAS)


_threads = threading.local()


def tables_own():
	if not hasattr(_threads, "tables"):
		_threads.tables = Tables()
	return _threads.tables


def frames(data):
	"""The granules: the side information, and the bits of the main data as a number and how many they are."""
	at, held, out = 0, b"", []
	while at + 4 <= len(data):
		if data[at:at + 3] == b"TAG":
			break
		head = int.from_bytes(data[at:at + 4])
		if head >> 17 != 0x7FF9 or head >> 10 & 3 or head >> 6 & 3 != 3 or not 0 < head >> 12 & 15 < 15:
			raise ValueError("not an MPEG-2 layer III of one channel at %d Hz, at %d" % (RATE, at))
		size = GRANULE // 8 * 1000 * KBITS[head >> 12 & 15] // RATE + (head >> 9 & 1)
		if at + size > len(data):
			break
		body = at + 4 + (0 if head >> 16 & 1 else 2)
		side = int.from_bytes(data[body:body + SIDE_BYTES])
		back = side >> 64
		main = data[body + SIDE_BYTES:at + size]
		out.append((side, held[len(held) - back:] + main if back <= len(held) else None))
		held = (held + main)[-255:]
		at += size
	return out


def spectrum(own, side, main):
	"""The granule's 576 lines, before the antialias, and its (block's kind, mixed). None where its bits began in a frame that isn't there."""
	if main is None:
		return [own.zero] * GRANULE, 0, 0
	place = 63
	longs_at, shorts_at, pretab, powers = own.long, own.short, own.pretab, own.powers

	def field(size):
		nonlocal place
		place -= size
		return side >> place & (1 << size) - 1

	total, big, gain, compress = field(12), field(9), field(8), field(9)
	kind = mixed = 0
	below = (0, 0, 0)
	if field(1):
		kind, mixed = field(2), field(1)
		tables = field(5), field(5), 0
		below = field(3), field(3), field(3)
		edges = (36 if kind == 2 and not mixed else longs_at[8]), GRANULE
	else:
		tables = field(5), field(5), field(5)
		first = field(4) + 1
		edges = longs_at[first], longs_at[min(first + field(3) + 1, 22)]
	coarse, quad = field(1), field(1)

	size = len(main) * 8
	bits = int.from_bytes(main)
	at = 0

	def take(count):
		nonlocal at
		at += count
		return bits >> size - at & (1 << count) - 1

	# The scale factors.
	pre = 0
	if compress < 400:
		lengths, which = (compress // 16 // 5, compress // 16 % 5, compress % 16 // 4, compress % 4), 0
	elif compress < 500:
		lengths, which = ((compress - 400) // 4 // 5, (compress - 400) // 4 % 5, compress % 4, 0), 1
	else:
		lengths, which, pre = ((compress - 500) // 3, (compress - 500) % 3, 0, 0), 2, 1
	factors = [take(length) if length else 0 for length, count in zip(lengths, FACTORS[which][0 if kind != 2 else 2 if mixed else 1]) for _ in range(count)]
	factors += [0] * 39

	# The bands: where each ends, and what its lines are multiplied by.
	ends, steps = [], []
	scale = 1 if coarse else .5
	at_factor = 0
	longs = 22 if kind != 2 else 6 if mixed else 0
	for band in range(longs):
		ends.append(longs_at[band + 1])
		steps.append(2. ** ((gain - 210) / 4 - scale * (factors[at_factor] + pre * pretab[band])))
		at_factor += 1
	if kind == 2:
		for band in range(3 if mixed else 0, 13):
			for w in range(3):
				ends.append((ends[-1] if ends else 0) + shorts_at[band + 1] - shorts_at[band])
				steps.append(2. ** ((gain - 210) / 4 - 2 * below[w] - scale * factors[at_factor]))
				at_factor += 1

	values = [0] * GRANULE
	line = 0
	mask = (1 << PEEK) - 1
	# Room to look past the end.
	bits <<= 32
	size += 32
	for number, edge in zip(tables, (*edges, GRANULE)):
		edge = min(edge, 2 * big)
		if line >= edge:
			continue
		if number == 0:
			line = edge
			continue
		quick, longer, side_, linbits = own.huffman[number]
		while line < edge:
			found = quick[bits >> size - at - PEEK & mask]
			if found:
				symbol, length = found
			else:
				length = PEEK + 1
				while (length, bits >> size - at - length & (1 << length) - 1) not in longer:
					length += 1
					if length > 19:
						raise ValueError("a code that isn't one")
				symbol = longer[length, bits >> size - at - length & (1 << length) - 1]
			at += length
			for value in divmod(symbol, side_):
				if value:
					if value == 15 and linbits:
						value += take(linbits)
					if take(1):
						value = -value
					values[line] = value
				line += 1
	quick, longer = own.quads[quad]
	while at < total and line <= GRANULE - 4:
		symbol, length = quick[bits >> size - at - PEEK & mask]
		at += length
		four = []
		for bit in (8, 4, 2, 1):
			four.append((-1 if take(1) else 1) if symbol & bit else 0)
		if at > total:
			# The last code goes past the granule's bits: it is the filling's.
			break
		values[line:line + 4] = four
		line += 4

	lines = [own.zero] * GRANULE
	begin = 0
	for end, step in zip(ends, steps):
		for i in range(begin, min(end, line)):
			value = values[i]
			if value:
				lines[i] = powers[value] * step if value > 0 else -powers[-value] * step
		begin = end
	if kind == 2:
		# The three windows of a band come one after the other: the lines of the three go together.
		begin = longs_at[6] if mixed else 0
		sorted_ = lines[:begin]
		for band in range(3 if mixed else 0, 13):
			width = shorts_at[band + 1] - shorts_at[band]
			for i in range(width):
				sorted_ += (lines[begin + i], lines[begin + width + i], lines[begin + 2 * width + i])
			begin += 3 * width
		lines = sorted_
	return lines, kind, mixed


def _piece(granules, begin, end):
	"""The samples of the granules from begin to end."""
	own = tables_own()
	imdct, cosines, windows, alias = own.imdct, own.cosines, own.windows, own.alias
	silence = [own.zero] * BAND_LINES
	overlap = [silence] * BANDS
	memory = [[own.zero] * 64] * 16
	out = array.array("d")
	for number in range(max(0, begin - WARM), end):
		lines, kind, mixed = spectrum(own, *granules[number])
		for border in range(18, GRANULE if kind != 2 else 36 if mixed else 0, 18):
			for i, (cs, ca) in enumerate(alias):
				up, down = lines[border - 1 - i], lines[border + i]
				if up or down:
					lines[border - 1 - i], lines[border + i] = up * cs - down * ca, down * cs + up * ca
		bands = []
		for band in range(BANDS):
			part = lines[band * 18:band * 18 + 18]
			if any(part):
				rows = imdct[0 if mixed and band < 2 else kind]
				made = [sumprod(row, part) for row in rows]
				now = [a + b for a, b in zip(made, overlap[band])]
				overlap[band] = made[18:]
			else:
				now, overlap[band] = overlap[band], silence
			if band & 1 and now is not silence:
				now = [-v if i & 1 else v for i, v in enumerate(now)]
			bands.append(now)
		for slot in zip(*bands):
			b = [sumprod(row, slot) for row in cosines]
			# The 64 values of the matrixing are the 32 of a cosine transform, turned and negated.
			turned = [-v for v in b]
			memory = [b[16:] + [own.zero] + turned[:0:-1] + turned[:16]] + memory[:15]
			if number >= begin:
				parts = [memory[i][32:] if i & 1 else memory[i][:32] for i in range(16)]
				out.extend(map(sumprod, windows, zip(*parts)))
	return out


def mp3_decode(data, pool=None):
	"""The samples, -1 to 1, at RATE. With a pool, by pieces at once: they are the same ones."""
	granules = frames(data)
	pieces = [(at, min(at + PIECE, len(granules))) for at in range(0, len(granules), PIECE)]
	out = array.array("d")
	for one in (pool.map if pool else map)(lambda piece: _piece(granules, *piece), pieces):
		out.extend(one)
	return out


TAPS, CUTOFF, BETA = 32, .97, 9.
_once = threading.Lock()


def _bessel(x):
	"""I0."""
	total = term = 1.
	n = 1
	while term > total * 1e-18:
		term *= (x / 2 / n) ** 2
		total += term
		n += 1
	return total


def _filters(rate):
	with _once:
		return _filters_make(rate)


@functools.cache
def _filters_make(rate):
	"""The rows of the filter by phase, for `rate` out of RATE: how many phases, and how many of them a sample moves on."""
	shared = math.gcd(rate, RATE)
	phases, move = rate // shared, RATE // shared
	factor = min(rate * CUTOFF / RATE, 1.)
	taps = math.ceil(TAPS / factor)
	taps += taps & 1
	middle = (taps - 1) // 2
	rows = []
	for phase in range(phases):
		row = []
		for i in range(taps):
			x = math.pi * (i - middle - phase / phases) * factor
			w = 2 * x / (factor * taps * math.pi)
			row.append((math.sin(x) / x if x else 1.) * _bessel(BETA * math.sqrt(max(0., 1 - w * w))))
		rows.append(row)
	whole = sum(rows[0])
	return [[v / whole for v in row] for row in rows], phases, move, taps


def pcm_resample(samples, rate, pool=None, gain=1.):
	"""16-bit samples at `rate`, by `gain`."""
	rows, phases, move, taps = _filters(rate)
	middle, count, full = (taps - 1) // 2, len(samples), 32768 * gain
	if count <= taps:
		raise ValueError("a sound of %d samples" % count)
	# The end is mirrored by half of what the filter had not gone past when the samples ran out.
	first = -(-(count + middle - taps + 1) * phases // move)
	left = count + middle - first * move // phases
	mirrored = (min(left, taps) + 1) // 2
	wide = samples[1:middle + 1][::-1] + samples + samples[:-mirrored - 1:-1]
	total = -(-(len(wide) - taps + 1) * phases // move)

	def part(begin):
		own = _own(rows)
		end = min(begin + (1 << 16), total)
		base = begin * move // phases
		mine = wide[base:(end - 1) * move // phases + taps].tolist()
		out = array.array("h")
		for n in range(begin, end):
			at, phase = divmod(n * move, phases)
			at -= base
			value = round(sumprod(own[phase], mine[at:at + taps]) * full)
			out.append(-32768 if value < -32768 else 32767 if value > 32767 else value)
		return out

	out = array.array("h")
	for one in (pool.map if pool else map)(part, range(0, total, 1 << 16)):
		out.extend(one)
	return out
