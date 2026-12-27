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

/* A block: how many, and for each the places of its name and its bytes and its size. The names are in order. */
const uint8_t *FindIn(const uint8_t *data, std::string_view name, size_t *size)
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
		if (order == 0) {
			*size = Number(entry + 8);
			return data + Number(entry + 4);
		}
		(order < 0 ? high : low) = order < 0 ? middle : middle + 1;
	}
	return nullptr;
}

/* The tables have a block of their own while they are read, or are in the other. */
const uint8_t *Find(std::string_view name, size_t *size)
{
	const uint8_t *found = FindIn(platform_data(), name, size);
	return found != nullptr || platform_tables() == nullptr ? found : FindIn(platform_tables(), name, size);
}

} // namespace

std::string FailedToOpenFileErrorMessage(std::string_view path, std::string_view)
{
	return "no file: " + std::string(path);
}

bool GetFileSize(const char *path, std::uintmax_t *size)
{
	size_t found;
	if (Find(path, &found) == nullptr)
		return false;
	*size = found;
	return true;
}

AssetRef FindAsset(std::string_view filename)
{
	AssetRef ref;
	size_t size;
	ref.path[0] = '\0';
	if (filename.size() < sizeof(ref.path) && Find(filename, &size) != nullptr) {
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
	const uint8_t *data = Find(ref.path, &size);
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
	const uint8_t *data = Find(path, &size);
	if (data == nullptr)
		return std::unexpected(FailedToOpenFileErrorMessage(path, {}));
	std::unique_ptr<char[]> copy { new char[size] };
	std::memcpy(copy.get(), data, size);
	return AssetData { std::move(copy), size };
}

std::expected<AssetData, std::string> LoadIntegralAsset(std::string_view path) { return LoadAsset(path); }

} // namespace devilution
