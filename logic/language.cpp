/**
 *    Name:         language.cpp
 *    Description:  utils/language.h's work and language.h's. A text is found by its hash, so that the English ones aren't there twice; one that
 *                  isn't in the file, or is already in Spanish, comes back as it came.
 *    Version:      0.2.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include "language.h"

#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <vector>

#include "inflate.h"

namespace {

constexpr uint32_t HashFirst = 2166136261u;
constexpr uint32_t Speech = 0x8000;
constexpr size_t HeaderSize = 12;

const uint8_t *File;
uint32_t Count, SpeechCount, PieceCount, PieceMost;
const uint8_t *Pieces, *Hashes, *Refs, *Speeches, *Short;
bool Spanish;
std::string Spoken;

/* Byte by byte: a PC reads the same file. */
uint32_t Half(const uint8_t *at) { return at[0] << 8 | at[1]; }
uint32_t Word(const uint8_t *at) { return Half(at) << 16 | Half(at + 2); }

uint32_t Hash(uint32_t value, std::string_view text)
{
	for (const char c : text)
		value = (value ^ static_cast<uint8_t>(c)) * 16777619u;
	return value;
}

const char *SpeechGet(uint32_t number)
{
	const uint8_t *const speech = Speeches + number * 4;
	uint8_t *const piece = static_cast<uint8_t *>(std::malloc(PieceMost));

	if (piece == nullptr)
		return nullptr;
	inflate(File + Word(Pieces + Half(speech) * 4), piece);
	Spoken = reinterpret_cast<const char *>(piece + Half(speech + 2));
	std::free(piece);
	return Spoken.c_str();
}

const char *Find(uint32_t hash)
{
	uint32_t low = 0, high = Count;

	if (!Spanish)
		return nullptr;
	while (low < high) {
		const uint32_t middle = (low + high) / 2, one = Word(Hashes + middle * 4);
		if (one == hash) {
			const uint32_t ref = Half(Refs + middle * 2);
			return (ref & Speech) != 0 ? SpeechGet(ref & ~Speech) : reinterpret_cast<const char *>(Short + ref);
		}
		(one < hash ? low : high) = one < hash ? middle + 1 : middle;
	}
	return nullptr;
}

} // namespace

extern "C" void language_file(const uint8_t *file)
{
	if (std::memcmp(file, "LNG1", 4) != 0)
		return;
	File = file;
	Count = Half(file + 4);
	SpeechCount = Half(file + 6);
	PieceCount = Half(file + 8);
	PieceMost = Half(file + 10);
	Pieces = file + HeaderSize;
	Hashes = Pieces + (PieceCount + 1) * 4;
	Refs = Hashes + Count * 4;
	Speeches = Refs + Count * 2;
	Short = Speeches + SpeechCount * 4;
}

extern "C" void language_spanish_set(bool spanish) { Spanish = spanish && File != nullptr; }
extern "C" bool language_spanish(void) { return Spanish; }

extern "C" const char *language_text(const char *english)
{
	const char *const found = Spanish ? Find(Hash(HashFirst, english)) : nullptr;
	return found != nullptr ? found : english;
}

std::string_view GetLanguageCode() { return Spanish ? "es" : "en"; }
bool HasTranslation(const std::string &locale) { return true; }
void LanguageInitialize() { }
std::string_view LanguageTranslate(const char *key) { return language_text(key); }

std::string_view LanguagePluralTranslate(const char *singular, std::string_view plural, int count)
{
	const char *const found = Spanish ? Find(Hash(Hash(HashFirst, count == 1 ? "\1" : "\2"), singular)) : nullptr;
	return found != nullptr ? std::string_view(found) : count == 1 ? std::string_view(singular) : plural;
}

std::string_view LanguageParticularTranslate(std::string_view context, std::string_view message)
{
	const char *const found = Spanish ? Find(Hash(Hash(Hash(HashFirst, context), "\4"), message)) : nullptr;
	return found != nullptr ? std::string_view(found) : message;
}

namespace devilution {
std::vector<std::string> GetLocales() { return {}; }
} // namespace devilution
