/**
 *    Name:         stubs.cpp
 *    Description:  Made by tools/stubs.py: what the logic's link lacks. A program that has one of its own has that one.
 */
#include "platform.h"

#define NAME_(p, n) #p #n
#define NAME(p, n) NAME_(p, n)
#define STUB(n) extern "C" __attribute__((weak)) void stub_##n() asm(NAME(__USER_LABEL_PREFIX__, n)); void stub_##n() { platform_say("missing: " #n "\n"); platform_stop(); }
#define STUB_QUIET(n) extern "C" __attribute__((weak)) void stub_##n() asm(NAME(__USER_LABEL_PREFIX__, n)); void stub_##n() {}
#define STUB_DATA(n) extern "C" char stub_##n[256] asm(NAME(__USER_LABEL_PREFIX__, n)); alignas(16) char stub_##n[256];

STUB(_ZN10devilution10RemoveFileEPKc)
STUB(_ZN10devilution10RenameFileEPKcS1_)
STUB_QUIET(_ZN10devilution11ClearCursorEv)
STUB_QUIET(_ZN10devilution11UnloadFontsEv)
STUB_DATA(_ZN10devilution11gSaveNumberE)
STUB(_ZN10devilution12gamemenu_offEv)
STUB(_ZN10devilution13ClxApplyTransENS_13ClxSpriteListEPKh)
STUB(_ZN10devilution13ClxApplyTransENS_14ClxSpriteSheetEPKh)
STUB_DATA(_ZN10devilution15ConnectionNamesE)
STUB(_ZN10devilution15PlayInGameMovieEPKc)
STUB_DATA(_ZN10devilution16AutoMapShowItemsE)
STUB(_ZN10devilution17SetHardwareCursorENS_10CursorInfoE)
STUB(_ZN10devilution19LoadLanguageArchiveEv)
STUB(_ZN10devilution20GetCurrentCursorInfoEv)
STUB(_ZN10devilution20palette_update_cavesEv)
STUB(_ZN10devilution21ReadModManifestByNameESt17basic_string_viewIcSt11char_traitsIcEE)
STUB(_ZN10devilution22SetLogicalPaletteColorEjRK9SDL_Color)
STUB(_ZN10devilution24DisplayFatalErrorAndExitESt17basic_string_viewIcSt11char_traitsIcEES3_)
STUB(_ZN10devilution26DefaultDropAnimForItemTypeENS_8ItemTypeE)
STUB(_ZN10devilution27mainmenu_select_hero_dialogEPNS_8GameDataE)
STUB(_ZN10devilution3Ini3setESt17basic_string_viewIcSt11char_traitsIcEES4_ONSt7__cxx1112basic_stringIcS3_SaIcEEE)
STUB(_ZN10devilution3Ini3setESt17basic_string_viewIcSt11char_traitsIcEES4_S4_)
STUB(_ZN10devilution3Ini3setESt17basic_string_viewIcSt11char_traitsIcEES4_b)
STUB(_ZN10devilution3Ini3setESt17basic_string_viewIcSt11char_traitsIcEES4_i)
STUB(_ZN10devilution8OpenFileEPKcS1_)
STUB(_ZN10devilution8ToStringENS_13GamepadLayoutENS_16ControllerButtonE)
STUB_DATA(_ZN10devilution8providerE)
STUB_DATA(_ZN10devilution9ArtCursorE)
STUB(_ZNK10devilution3Ini10getUtf8BufESt17basic_string_viewIcSt11char_traitsIcEES4_S4_Pcj)
STUB(_ZNK10devilution3Ini10getUtf8BufESt17basic_string_viewIcSt11char_traitsIcEES4_S4_Pcm)
STUB(_ZNK10devilution3Ini3getESt17basic_string_viewIcSt11char_traitsIcEES4_)
STUB(_ZNK10devilution3Ini6getIntESt17basic_string_viewIcSt11char_traitsIcEES4_i)
STUB(_ZNK10devilution3Ini7getBoolESt17basic_string_viewIcSt11char_traitsIcEES4_b)
STUB(_ZNK10devilution3Ini7getKeysB5cxx11ESt17basic_string_viewIcSt11char_traitsIcEE)
STUB(_ZNK10devilution3Ini9getStringESt17basic_string_viewIcSt11char_traitsIcEES4_S4_)
