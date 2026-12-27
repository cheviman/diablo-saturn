/**
 *    Name:         store.cpp
 *    Description:  store.h's work: a level's 170 KB are nearly all maps with long runs of one value, so a run is a count and a value.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstring>

#include "platform.h"
#include "store.h"
#include "utils/file_util.h"

namespace devilution {
namespace {

constexpr size_t EntriesMost = 40;	/* 17 levels and the quests', kept twice at most */
constexpr size_t NameSize = 16;
constexpr size_t DotsMost = 128;	/* a count up to it is of bytes that follow; over it, less it and one more, of one byte repeated */
constexpr size_t RunMost = 128;
constexpr size_t RunLeast = 3;

struct Entry {
	char name[NameSize];
	uint32_t place, packed, size;
} Entries[EntriesMost];
size_t EntryCount;

Entry *Find(const char *name)
{
	for (size_t i = 0; i < EntryCount; i++)
		if (std::strncmp(Entries[i].name, name, NameSize) == 0)
			return &Entries[i];
	return nullptr;
}

/* A path's last name, and whether there is one: the game's folders end with a separator. */
const char *Last(const char *path)
{
	const char *last = path;
	for (; *path != '\0'; path++)
		if (*path == '/' || *path == '\\')
			last = path + 1;
	return last;
}

} // namespace

void StoreRemove(const char *name)
{
	Entry *entry = Find(name);
	if (entry == nullptr)
		return;

	uint32_t room;
	uint8_t *const store = platform_store(&room);
	const uint32_t place = entry->place, packed = entry->packed;
	const Entry &end = Entries[EntryCount - 1];
	std::memmove(store + place, store + place + packed, end.place + end.packed - place - packed);
	for (; entry + 1 != Entries + EntryCount; entry++) {
		entry[0] = entry[1];
		entry->place -= packed;
	}
	EntryCount--;
}

void StoreWrite(const char *name, const uint8_t *from, size_t size)
{
	StoreRemove(name);

	uint32_t room;
	uint8_t *const store = platform_store(&room);
	const uint32_t place = EntryCount == 0 ? 0 : Entries[EntryCount - 1].place + Entries[EntryCount - 1].packed;
	uint8_t *to = store + place;
	uint8_t *const end = store + room;
	size_t at = 0;

	while (at < size && EntryCount < EntriesMost && static_cast<size_t>(end - to) > DotsMost + 1) {
		size_t run = 1;
		while (at + run < size && run < RunMost && from[at + run] == from[at])
			run++;
		if (run >= RunLeast) {
			*to++ = static_cast<uint8_t>(DotsMost + run - 1);
			*to++ = from[at];
			at += run;
			continue;
		}
		uint8_t *const count = to++;
		size_t dots = 0;
		while (at < size && dots < DotsMost - 1 && !(at + 2 < size && from[at] == from[at + 1] && from[at] == from[at + 2])) {
			*to++ = from[at++];
			dots++;
		}
		*count = static_cast<uint8_t>(dots);
	}
	if (at != size) {
		/* The level is made again when the hero comes back, as one never seen. */
		platform_say("no room to keep %s\n", name);
		return;
	}
	Entry &entry = Entries[EntryCount++];
	std::strncpy(entry.name, name, NameSize);
	entry.place = place;
	entry.packed = static_cast<uint32_t>(to - store) - place;
	entry.size = static_cast<uint32_t>(size);
	platform_say("kept %s: %lu bytes in %lu, %lu of %lu used\n", name, static_cast<unsigned long>(size), static_cast<unsigned long>(entry.packed),
	    static_cast<unsigned long>(place + entry.packed), static_cast<unsigned long>(room));
}

const uint8_t *StoreRead(const char *name, size_t *size)
{
	const Entry *entry = Find(name);
	*size = 0;
	if (entry == nullptr)
		return nullptr;

	uint32_t room;
	const uint8_t *from = platform_store(&room) + entry->place;
	const uint8_t *const end = from + entry->packed;
	uint8_t *const start = platform_scratch(entry->size);
	uint8_t *to = start;

	while (from != end) {
		const size_t count = *from++;
		if (count < DotsMost) {
			std::memcpy(to, from, count);
			from += count;
			to += count;
		} else {
			std::memset(to, *from++, count - DotsMost + 1);
			to += count - DotsMost + 1;
		}
	}
	*size = entry->size;
	return start;
}

bool StoreHas(const char *name) { return Find(name) != nullptr; }

void StoreRename(const char *from, const char *to)
{
	StoreRemove(to);
	Entry *entry = Find(from);
	if (entry != nullptr)
		std::strncpy(entry->name, to, NameSize);
}

/* The game's own names for these (utils/file_util.h): its folders always are. */
bool FileExists(const char *path) { return *Last(path) == '\0' || StoreHas(Last(path)); }
void RemoveFile(const char *path) { StoreRemove(Last(path)); }
void RenameFile(const char *from, const char *to) { StoreRename(Last(from), Last(to)); }

} // namespace devilution
