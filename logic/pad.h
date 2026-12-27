/**
 *    Name:         pad.h
 *    Description:  The Saturn's pad as the game's controls ask for it (patched-play/controls/plrctrls.cpp).
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstdint>

namespace devilution {

/* platform.h's buttons: the ones held in this tick, and the ones that weren't in the last. */
extern uint32_t PadHeld, PadPressed, PadReleased;

/* The hero hits where they are, without a step. */
bool PadStandGround();

} // namespace devilution
