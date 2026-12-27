/**
 *    Name:         sounds.h
 *    Description:  What logic/play.cpp tells logic/sounds.cpp.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

namespace devilution {

/* Once, before any of the others. */
void SoundsStart();
/* Before the next level's kinds are made, and once it is made. */
void SoundsLevelLeave();
void SoundsLevelReady();

} // namespace devilution
