/**
 *    Name:         kept.h
 *    Description:  A game kept from one day to the next. (Not save.h: that is one of Janus's, and janus.h would take this one.)
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

namespace devilution {

/* The hero, the quests and the levels' seeds, as they are now. A dead hero isn't kept. */
void GameSave();
/* Whether there is one that can be gone on with. */
bool GameThere();
/* Into MyPlayer and the rest, after InitQuests: false when there is none, and nothing is touched. */
bool GameLoad();

} // namespace devilution
