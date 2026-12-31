/**
 *    Name:         assets.cpp
 *    Description:  DevilutionX's files (engine/assets.hpp) out of one block of memory, tools/packlogic.py's, on the Saturn and on a PC.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cctype>
#include <cstdio>
#include <cstring>

#include "engine/assets.hpp"

#include "platform.h"

namespace devilution {

std::map<int, MpqArchiveT, std::greater<>> MpqArchives;
std::vector<std::string> OverridePaths;
bool HasHellfireMpq = false;
bool IsAssetIntegrityViolated = false;

namespace {

uint32_t Number(const uint8_t *at)
{
	return static_cast<uint32_t>(at[0]) << 24 | static_cast<uint32_t>(at[1]) << 16 | static_cast<uint32_t>(at[2]) << 8 | at[3];
}

/* The block's entry of a name, or nullptr. A block: how many, and for each the places of its name and its bytes and its size. The names
 * are in order. */
const uint8_t *FindIn(const uint8_t *data, std::string_view name)
{
	uint32_t low = 0, high = Number(data);

	while (low < high) {
		const uint32_t middle = (low + high) / 2;
		const uint8_t *entry = data + 4 + middle * 12;
		const char *one = reinterpret_cast<const char *>(data + Number(entry));
		int order = 0;
		for (size_t i = 0; order == 0; i++) {
			const char c = i < name.size() ? (name[i] == '\\' ? '/' : static_cast<char>(std::tolower(name[i]))) : '\0';
			order = static_cast<unsigned char>(c) - static_cast<unsigned char>(one[i]);
			if (c == '\0')
				break;
		}
		if (order == 0)
			return entry;
		(order < 0 ? high : low) = order < 0 ? middle : middle + 1;
	}
	return nullptr;
}

/* The town's maps, out of the block: their names' first letters, where the data file has them, and which entry each is. */
constexpr std::string_view Away = "levels/towndata/";
constexpr size_t AwayMost = 12;
struct AwayFile {
	uint32_t entry, place;
} AwayFiles[AwayMost];
size_t AwayCount;

/* The tables have a block of their own while they are read, or are in the other. `bytes`: whether they are going to be read; without, an
 * answer that isn't nullptr says that there is such a file, and its bytes, if away, stay where they are. */
const uint8_t *Find(std::string_view name, size_t *size, bool bytes)
{
	const uint8_t *data = platform_data();
	const uint8_t *entry = FindIn(data, name);

	if (entry == nullptr && platform_tables() != nullptr) {
		data = platform_tables();
		entry = FindIn(data, name);
	}
	if (entry == nullptr)
		return nullptr;
	*size = Number(entry + 8);
	const uint32_t place = Number(entry + 4);
	if (place != 0)
		return data + place;
	if (!bytes)
		return data;
	/* All of them at once, in whole: a town asks for each in turn. */
	const uint32_t first = AwayFiles[0].place, end = AwayFiles[AwayCount - 1].place + Number(data + 4 + AwayFiles[AwayCount - 1].entry * 12 + 8);
	const uint8_t *const all = platform_data_away(first, end - first);
	const uint32_t which = static_cast<uint32_t>(entry - data - 4) / 12;
	for (size_t i = 0; i < AwayCount; i++)
		if (AwayFiles[i].entry == which)
			return all + (AwayFiles[i].place - first);
	return nullptr;
}

void NumberPut(uint8_t *at, uint32_t value)
{
	for (int i = 0; i < 4; i++)
		at[i] = static_cast<uint8_t>(value >> (24 - 8 * i));
}

} // namespace

std::string FailedToOpenFileErrorMessage(std::string_view path, std::string_view)
{
	return "no file: " + std::string(path);
}

bool GetFileSize(const char *path, std::uintmax_t *size)
{
	size_t found;
	if (Find(path, &found, false) == nullptr)
		return false;
	*size = found;
	return true;
}

AssetRef FindAsset(std::string_view filename)
{
	AssetRef ref;
	size_t size;
	ref.path[0] = '\0';
	if (filename.size() < sizeof(ref.path) && Find(filename, &size, false) != nullptr) {
		std::memcpy(ref.path, filename.data(), filename.size());
		ref.path[filename.size()] = '\0';
	} else {
		platform_say("no file: %.*s\n", static_cast<int>(filename.size()), filename.data());
	}
	return ref;
}

AssetHandle OpenAsset(AssetRef &&ref, bool)
{
	size_t size;
	const uint8_t *data = Find(ref.path, &size, true);
	return AssetHandle { data == nullptr ? nullptr : fmemopen(const_cast<uint8_t *>(data), size, "rb") };
}

AssetHandle OpenAsset(std::string_view filename, bool threadsafe)
{
	return OpenAsset(FindAsset(filename), threadsafe);
}

AssetHandle OpenAsset(std::string_view filename, size_t &fileSize, bool threadsafe)
{
	AssetRef ref = FindAsset(filename);
	fileSize = ref.ok() ? ref.size() : 0;
	return OpenAsset(std::move(ref), threadsafe);
}

AssetHandle OpenIntegralAsset(AssetRef &&ref, bool threadsafe) { return OpenAsset(std::move(ref), threadsafe); }
AssetHandle OpenIntegralAsset(std::string_view filename, bool threadsafe) { return OpenAsset(filename, threadsafe); }
AssetHandle OpenIntegralAsset(std::string_view filename, size_t &fileSize, bool threadsafe) { return OpenAsset(filename, fileSize, threadsafe); }
SDL_IOStream *OpenAssetAsSdlRwOps(std::string_view, bool) { return nullptr; }

std::expected<AssetData, std::string> LoadAsset(std::string_view path)
{
	size_t size;
	const uint8_t *data = Find(path, &size, true);
	if (data == nullptr)
		return std::unexpected(FailedToOpenFileErrorMessage(path, {}));
	std::unique_ptr<char[]> copy { new char[size] };
	std::memcpy(copy.get(), data, size);
	return AssetData { std::move(copy), size };
}

std::expected<AssetData, std::string> LoadIntegralAsset(std::string_view path) { return LoadAsset(path); }

} // namespace devilution

/* The chunks, each a name and its bytes, lie in their entries' order: each moves down by what was taken out before it, and the taken files
 * keep their names. In multiples of 16 bytes, which is what the bytes after them are aligned to. */
uint32_t logic_data_trim(uint8_t *data, uint32_t size)
{
	using namespace devilution;
	const uint32_t count = Number(data);
	uint32_t removed = 0;

	AwayCount = 0;
	for (uint32_t i = 0; i < count; i++) {
		uint8_t *const entry = data + 4 + i * 12;
		const uint32_t name = Number(entry), place = Number(entry + 4), bytes = Number(entry + 8);
		const bool away = std::string_view(reinterpret_cast<const char *>(data + name)).starts_with(Away) && AwayCount < AwayMost;

		std::memmove(data + name - removed, data + name, (away ? place : place + bytes) - name);
		NumberPut(entry, name - removed);
		NumberPut(entry + 4, away ? 0 : place - removed);
		if (away) {
			AwayFiles[AwayCount++] = { i, place };
			removed += bytes & ~15u;
		}
	}
	return size - removed;
}
