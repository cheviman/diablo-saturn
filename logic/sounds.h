/**
 *    Name:         sounds.h
 *    Description:  What logic/play.cpp tells logic/sounds.cpp.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

namespace devilution {

/* The volumes the player chooses, 0 to SoundsVolumeMost: 0 is silence. The music's are the SCSP's own for the CD, 6 dB apart; the effects'
 * are 4 dB apart. The first ones are as the game was mixed. */
constexpr int SoundsVolumeMost = 7, SoundsMusicFirst = 6, SoundsEffectsFirst = 7;
void SoundsVolumes(int music, int effects);
/* An effect, to hear how loud they are. */
void SoundsTry();
/* Once, before any of the others. */
void SoundsStart();
/* Before the next level's kinds are made, and once it is made. */
void SoundsLevelLeave();
void SoundsLevelReady();

} // namespace devilution
