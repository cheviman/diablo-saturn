/**
 *    Name:         noscreen.cpp
 *    Description:  What the game that is played asks of the parts that aren't in it: the original's own drawing, where the mouse is on the
 *                  screen, and the levels past the shareware's four, which stop the game if one is ever asked for.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cstdint>

#include "engine/displacement.hpp"
#include "engine/point.hpp"
#include "engine/render/scrollrt.h"
#include "levels/crypt.h"
#include "levels/gendung.h"
#include "utils/ui_fwd.h"

#include "platform.h"

#define NAME_(p, n) #p #n
#define NAME(p, n) NAME_(p, n)
#define STOP(n) extern "C" void no_##n() asm(NAME(__USER_LABEL_PREFIX__, n)); void no_##n() { platform_say("missing: " #n "\n"); platform_stop(); }
#define QUIET(n) extern "C" int no_##n() asm(NAME(__USER_LABEL_PREFIX__, n)); int no_##n() { return 0; }
/* Only read, and only in the levels that aren't here. */
#define ZEROS(n) extern "C" char no_##n[64] asm(NAME(__USER_LABEL_PREFIX__, n)); alignas(16) char no_##n[64];

#ifndef DIABLO_UI	/* the panels draw for real (game/ui.cpp) */
QUIET(_ZN10devilution16IsPointWithinClxENS_7PointOfIiEENS_9ClxSpriteE)
QUIET(_ZN10devilution7ClxDrawERKNS_7SurfaceENS_7PointOfIiEENS_9ClxSpriteE)
QUIET(_ZN10devilution17ClearClxDrawCacheEv)
#endif

QUIET(_ZN10devilution26LoadPaletteAndInitBlendingEPKc)
QUIET(_ZN10devilution21InitVirtualGamepadGFXEv)
QUIET(_ZN10devilution16PlaceCryptLightsEv)
QUIET(_ZN10devilution13LoadRndLvlPalENS_12dungeon_typeE)
QUIET(_ZN10devilution24DeactivateVirtualGamepadEv)
QUIET(_ZN10devilution22ActivateVirtualGamepadEv)
QUIET(_ZN10devilution21FreeVirtualGamepadGFXEv)
QUIET(_ZN10devilution17InitModifierHintsEv)
QUIET(_ZN10devilution15InitCryptPiecesEv)

QUIET(_ZN10devilution12gamemenu_offEv)
QUIET(_ZN10devilution15PlayInGameMovieEPKc)
QUIET(_ZN10devilution22SetLogicalPaletteColorEjRK9SDL_Color)
QUIET(_ZN10devilution17SetHardwareCursorENS_10CursorInfoE)

STOP(_ZN10devilution13LoadL3DungeonB5cxx11EPKcNS_7PointOfIiEE)
STOP(_ZN10devilution13LoadL2DungeonB5cxx11EPKcNS_7PointOfIiEE)
STOP(_ZN10devilution13LoadL4DungeonB5cxx11EPKcNS_7PointOfIiEE)
STOP(_ZN10devilution20SetCryptSetPieceRoomEv)
STOP(_ZN10devilution17FixCryptDirtTilesEv)
STOP(_ZN10devilution17CryptSubstitutionEv)
STOP(_ZN10devilution16PlaceCryptStairsENS_9lvl_entryE)
STOP(_ZN10devilution16LoadPreL2DungeonEPKc)
STOP(_ZN10devilution15CreateL4DungeonEjNS_9lvl_entryE)
STOP(_ZN10devilution15CreateL4DungeonEmNS_9lvl_entryE)	/* the SH-2's uint32_t is a long */
STOP(_ZN10devilution15CreateL3DungeonEjNS_9lvl_entryE)
STOP(_ZN10devilution15CreateL3DungeonEmNS_9lvl_entryE)	/* the SH-2's uint32_t is a long */
STOP(_ZN10devilution15CreateL2DungeonEjNS_9lvl_entryE)
STOP(_ZN10devilution15CreateL2DungeonEmNS_9lvl_entryE)	/* the SH-2's uint32_t is a long */
STOP(_ZN10devilution13SetCornerRoomEv)
STOP(_ZN10devilution12SetCryptRoomEv)

ZEROS(_ZN10devilution7UberRowE)
ZEROS(_ZN10devilution7UberColE)
ZEROS(_ZN10devilution22UberDiabloMonsterIndexE)
ZEROS(_ZN10devilution11DiabloQuad1E)
ZEROS(_ZN10devilution11DiabloQuad2E)
ZEROS(_ZN10devilution11DiabloQuad3E)
ZEROS(_ZN10devilution11DiabloQuad4E)
ZEROS(_ZN10devilution16IsUberRoomOpenedE)
ZEROS(_ZN10devilution20IsUberLeverActivatedE)
ZEROS(_ZN10devilution19VirtualGamepadStateE)
ZEROS(_ZN10devilution11ChatLogFlagE)

namespace devilution {

/* The original's screen, by which its panels have their places. */
uint16_t gnScreenWidth = 640;
uint16_t gnScreenHeight = 480;
uint16_t gnViewportHeight = 352;
uint16_t GetScreenWidth() { return 640; }
uint16_t GetScreenHeight() { return 480; }

/* levels/crypt.cpp's, the one thing of that file that the cathedral uses: the stairs up of its second to fourth levels. */
extern const Miniset L5STAIRSUP;
const Miniset L5STAIRSUP {
	{ 4, 4 },
	{ { 22, 22, 22, 22 }, { 2, 2, 2, 2 }, { 13, 13, 13, 13 }, { 13, 13, 13, 13 } },
	{ { 0, 66, 23, 0 }, { 63, 64, 65, 0 }, { 0, 67, 68, 0 }, { 0, 0, 0, 0 } }
};

bool gmenu_is_active() { return false; }

/* Only the mouse asks for the tile under it: with a pad they serve the panels alone, and any tile will do. */
void ShiftGrid(Point *, int, int) {}
void CalcTileOffset(int *x, int *y) { *x = *y = 0; }
void TilesInView(int *columns, int *rows) { *columns = 10; *rows = 11; }
int RowsCoveredByPanel() { return 0; }
Point GetScreenPosition(Point) { return {}; }
Displacement GetOffsetForWalking(const AnimationInfo &, const Direction, bool) { return {}; }

} // namespace devilution
