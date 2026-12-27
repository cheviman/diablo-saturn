/**
 *    Name:         base.h
 *    Description:  base.cpp's, for logic/main.cpp and logic/play.cpp.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <expected>
#include <string>

namespace devilution {

/* Says what failed and stops. */
void Check(const char *what, const std::expected<void, std::string> &result);
/* The state's sum, a field at a time so that neither the order of a word's bytes nor a pointer's size is in it. */
uint32_t Sum();
void TablesLoad();
/* InitSingle (multi.cpp), with no saved hero. */
std::expected<void, std::string> NetworkMake();
/* The level's own monsters down to so many: the last ones placed go, so that a pack's leader stays before the ones it leads. */
void MonstersCut(size_t most);

} // namespace devilution
