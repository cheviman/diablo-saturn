/**
 *    Name:         pad.cpp
 *    Description:  DevilutionX's controllers (controls/controller.cpp and controller_motion.cpp) with the Saturn's pad for the only one.
 *    Version:      0.1.1
 *    Created:      26-12-2026
 *    Modified:     01-01-2027 (0.1.1: TargetSought)
 *    Author:       Sebastian Toyos
 */
#include "pad.h"

#include "controls/controller.h"
#include "controls/controller_motion.h"
#include "controls/padmapper.hpp"

#include "platform.h"

namespace devilution {

uint32_t PadHeld, PadPressed, PadReleased;

bool SimulatingMouseWithPadmapper;
float leftStickXUnscaled, leftStickYUnscaled, rightStickXUnscaled, rightStickYUnscaled;
float leftStickX, leftStickY, rightStickX, rightStickY;
bool leftStickNeedsScaling, rightStickNeedsScaling;

bool TargetSought;

bool PadStandGround() { return (PadHeld & PLATFORM_PAD_L) != 0; }

AxisDirection GetLeftStickOrDpadDirection(bool)
{
	AxisDirection result { AxisDirectionX_NONE, AxisDirectionY_NONE };

	if ((PadHeld & PLATFORM_PAD_UP) != 0)
		result.y = AxisDirectionY_UP;
	else if ((PadHeld & PLATFORM_PAD_DOWN) != 0)
		result.y = AxisDirectionY_DOWN;
	if ((PadHeld & PLATFORM_PAD_LEFT) != 0)
		result.x = AxisDirectionX_LEFT;
	else if ((PadHeld & PLATFORM_PAD_RIGHT) != 0)
		result.x = AxisDirectionX_RIGHT;
	return result;
}

/* What the game's own buttons and events would be asked for: play.cpp gives the actions itself. */
void ProcessControllerMotion(const SDL_Event &) {}
bool IsControllerMotion(const SDL_Event &) { return false; }
void SimulateRightStickWithPadmapper(ControllerButtonEvent) {}
void UnlockControllerState(const SDL_Event &) {}
StaticVector<ControllerButtonEvent, 4> ToControllerButtonEvents(const SDL_Event &) { return { ControllerButtonEvent { ControllerButton_NONE, false } }; }
bool IsControllerButtonPressed(ControllerButton) { return false; }
bool IsControllerButtonComboPressed(ControllerButtonCombo) { return false; }
bool HandleControllerAddedOrRemovedEvent(const SDL_Event &) { return false; }

} // namespace devilution
