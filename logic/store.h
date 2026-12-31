/**
 *    Name:         store.h
 *    Description:  The levels left behind, by name, packed in platform.h's memory for them.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstddef>
#include <cstdint>

namespace devilution {

/* The town's next seed, from the game's (logic/play.cpp). */
uint32_t SeedNext();

/* Takes the place of what had that name. */
void StoreWrite(const char *name, const uint8_t *from, size_t size);
/* In platform_scratch()'s memory, until that is asked for again; nullptr when there is none by that name. */
const uint8_t *StoreRead(const char *name, size_t *size);
bool StoreHas(const char *name);
/* The bytes the kept levels take of platform_store()'s. */
size_t StoreUsed();
void StoreRemove(const char *name);
void StoreRename(const char *from, const char *to);

} // namespace devilution
