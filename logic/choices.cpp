/**
 *    Name:         choices.cpp
 *    Description:  choices.h's work. The buttons are changed before the logic gets them (platform_pad_map), so that the game knows nothing of
 *                  it and a recorded one plays the same whatever the player has chosen. Each action has always one button: the one that
 *                  takes it gives its own to the one that had it. They are kept in a file of their own, of one block, which a new game
 *                  doesn't erase.
 *    Version:      0.2.0
 *    Created:      27-12-2026
 *    Modified:     01-01-2027 (0.2.0: the target that is looked for)
 *    Author:       Sebastian Toyos
 */
#include "choices.h"

#include <cstddef>
#include <cstring>
#include <utility>

#include "language.h"
#include "options.h"
#include "pad.h"
#include "platform.h"
#include "sounds.h"

namespace devilution {
namespace {

constexpr const char *FileName = "DIABLO_OPT";
constexpr uint32_t Magic = 0x444F5031;
constexpr unsigned Buttons = PLATFORM_PAD_BUTTONS;

/* The letters alone: the pad beside them says what they are. */
constexpr const char *ButtonNames[Buttons] = { "A", "B", "C", "X", "Y", "Z", "L", "R" };
/* What logic/play.cpp does with each one, in the same order. */
constexpr const char *ActionNames[Buttons] = { "Attack, talk", "Use, pick up", "Cast spell", "Healing potion", "Mana potion", "Inventory",
	"Stand ground", "Other spell" };
constexpr const char *LanguageNames[] = { "English", "Español" };
constexpr const char *Numbers[] = { "0", "1", "2", "3", "4", "5", "6", "7" };
static_assert(SoundsVolumeMost + 1 == std::size(Numbers));

/* 24 bytes: with the file's own 34, one block of the console's memory. */
struct Choices {
	uint32_t magic, sum;
	uint8_t music, effects;
	uint8_t language;	/* Language, or 0: the console's own */
	uint8_t helps_changed;	/* choices.h's bits, the ones that aren't as they are at first: 0 in the files of before each one */
	uint8_t reserved[4];
	uint8_t actions[Buttons];	/* by button */

	bool operator==(const Choices &) const = default;
};
static_assert(sizeof(Choices) == 24);

enum Language : uint8_t { LanguageConsole, LanguageEnglish, LanguageSpanish };

constexpr Choices First = { Magic, 0, SoundsMusicFirst, SoundsEffectsFirst, LanguageConsole, 0, {}, { 0, 1, 2, 3, 4, 5, 6, 7 } };

enum Main : uint8_t { MainLanguage, MainMusic, MainEffects, MainTarget, MainGold, MainBelt, MainControls, MainBack, MainRows };
enum : uint8_t { ControlsFirst = Buttons, ControlsBack, ControlsRows };
static_assert(ControlsRows <= OPTIONS_ROWS && MainRows <= OPTIONS_ROWS);

Choices Now = First, Kept = First;
bool Read, Opened, Controls, Lost;
unsigned Chosen;
options_page_t Page;

uint32_t SumOf(const Choices &choices)
{
	const uint8_t *const bytes = reinterpret_cast<const uint8_t *>(&choices);
	uint32_t sum = 2166136261u;

	for (size_t i = offsetof(Choices, music); i < sizeof(choices); i++)
		sum = (sum ^ bytes[i]) * 16777619u;
	return sum;
}

bool IsWhole(const Choices &choices)
{
	unsigned seen = 0;

	for (const uint8_t action : choices.actions)
		seen |= action < Buttons ? 1u << action : 0;
	return choices.magic == Magic && choices.sum == SumOf(choices) && choices.music <= SoundsVolumeMost && choices.effects <= SoundsVolumeMost
	    && choices.language <= LanguageSpanish && seen == (1u << Buttons) - 1;
}

/* The help that a line is about, or 0. */
uint8_t HelpOf(unsigned line) { return line == MainTarget ? HELP_TARGET : line == MainGold ? HELP_GOLD : line == MainBelt ? HELP_BELT : 0; }

bool HelpIs(uint8_t help) { return ((Now.helps_changed ^ HELPS_OFF_FIRST) & help) == 0; }

bool SpanishWanted() { return Now.language == LanguageConsole ? platform_spanish() : Now.language == LanguageSpanish; }

void Apply()
{
	SoundsVolumes(Now.music, Now.effects);
	platform_pad_map(Now.actions);
	GetOptions().Gameplay.autoGoldPickup.SetValue(HelpIs(HELP_GOLD));
	GetOptions().Gameplay.autoRefillBelt.SetValue(HelpIs(HELP_BELT));
	TargetSought = HelpIs(HELP_TARGET);
}

void Keep()
{
	Now.sum = SumOf(Now);
	if (Now == Kept)
		return;

	const platform_save_t state = platform_save_write(FileName, "OPTIONS", &Now, sizeof(Now));
	platform_say("options: kept, %d\n", static_cast<int>(state));
	Lost = state != PLATFORM_SAVE_OK && state != PLATFORM_SAVE_NOWHERE;
	if (state == PLATFORM_SAVE_OK)
		Kept = Now;
}

void Change(int step)
{
	if (Controls) {
		if (Chosen >= Buttons)
			return;
		const uint8_t action = static_cast<uint8_t>((Now.actions[Chosen] + Buttons + step) % Buttons);
		for (uint8_t &other : Now.actions) {
			if (other == action) {
				std::swap(other, Now.actions[Chosen]);
				break;
			}
		}
	} else if (Chosen == MainLanguage) {
		Now.language = language_spanish() ? LanguageEnglish : LanguageSpanish;
		language_spanish_set(SpanishWanted());
		return;
	} else if (HelpOf(Chosen) != 0) {
		Now.helps_changed ^= HelpOf(Chosen);
	} else if (Chosen == MainMusic || Chosen == MainEffects) {
		uint8_t &volume = Chosen == MainMusic ? Now.music : Now.effects;
		const int next = volume + step;
		if (next < 0 || next > SoundsVolumeMost)
			return;
		volume = static_cast<uint8_t>(next);
	} else {
		return;
	}
	Apply();
	if (!Controls && Chosen == MainEffects)
		SoundsTry();
}

void Back()
{
	if (Controls) {
		Controls = false;
		Chosen = MainControls;
	} else {
		options_close();
	}
}

void Choose()
{
	if (!Controls) {
		if (Chosen == MainControls) {
			Controls = true;
			Chosen = 0;
		} else if (Chosen == MainBack) {
			Back();
		} else if (Chosen == MainLanguage || HelpOf(Chosen) != 0) {
			Change(1);
		}
	} else if (Chosen == ControlsFirst) {
		std::memcpy(Now.actions, First.actions, sizeof(Now.actions));
		Apply();
	} else if (Chosen == ControlsBack) {
		Back();
	} else {
		Change(1);
	}
}

void PageMake()
{
	const auto &text = language_text;

	if (Controls) {
		Page = { text("Controls"), ControlsRows, Chosen, true, {} };
		for (unsigned i = 0; i < Buttons; i++)
			Page.rows[i] = { ButtonNames[i], text(ActionNames[Now.actions[i]]) };
		Page.rows[ControlsFirst] = { text("Original controls"), nullptr };
		Page.rows[ControlsBack] = { text("Back"), nullptr };
	} else {
		Page = { text("Options"), MainRows, Chosen, false, {} };
		Page.rows[MainLanguage] = { text("Language"), LanguageNames[language_spanish() ? 1 : 0] };
		Page.rows[MainMusic] = { text("Music volume"), Numbers[Now.music] };
		Page.rows[MainEffects] = { text("Effects volume"), Numbers[Now.effects] };
		Page.rows[MainTarget] = { text("Find the target by itself"), text(HelpIs(HELP_TARGET) ? "Yes" : "No") };
		Page.rows[MainGold] = { text("Pick up gold by itself"), text(HelpIs(HELP_GOLD) ? "Yes" : "No") };
		Page.rows[MainBelt] = { text("Refill the belt"), text(HelpIs(HELP_BELT) ? "Yes" : "No") };
		Page.rows[MainControls] = { text("Controls"), nullptr };
		Page.rows[MainBack] = { text("Back"), nullptr };
	}
}

} // namespace
} // namespace devilution

using namespace devilution;

extern "C" bool options_read(void)
{
	Choices read;

	if (Read)
		return SpanishWanted();
	Read = true;
	if (platform_save_read(FileName, &read, sizeof(read)) == PLATFORM_SAVE_OK && IsWhole(read))
		Now = read;
	Now.helps_changed = platform_helps_off(Now.helps_changed ^ HELPS_OFF_FIRST) ^ HELPS_OFF_FIRST;
	Now.sum = SumOf(Now);
	Kept = Now;
	return SpanishWanted();
}

extern "C" void options_load(void)
{
	language_spanish_set(options_read());
	platform_say("options: language %d, %s, music %d, effects %d, buttons %d%d%d%d%d%d%d%d\n", Now.language, language_spanish() ? "Spanish" : "English", Now.music, Now.effects, Now.actions[0], Now.actions[1],
	    Now.actions[2], Now.actions[3], Now.actions[4], Now.actions[5], Now.actions[6], Now.actions[7]);
	Apply();
}

extern "C" void options_open(void)
{
	Opened = true;
	Controls = false;
	Chosen = 0;
	PageMake();
}

extern "C" void options_close(void)
{
	if (!Opened)
		return;
	Opened = false;
	Keep();
}

extern "C" bool options_press(uint32_t pressed)
{
	const unsigned rows = Controls ? static_cast<unsigned>(ControlsRows) : static_cast<unsigned>(MainRows);

	if ((pressed & PLATFORM_PAD_UP) != 0)
		Chosen = (Chosen + rows - 1) % rows;
	else if ((pressed & PLATFORM_PAD_DOWN) != 0)
		Chosen = (Chosen + 1) % rows;
	else if ((pressed & PLATFORM_PAD_LEFT) != 0)
		Change(-1);
	else if ((pressed & PLATFORM_PAD_RIGHT) != 0)
		Change(1);
	else if ((pressed & PLATFORM_PAD_B) != 0)
		Back();
	else if ((pressed & (PLATFORM_PAD_A | PLATFORM_PAD_C | PLATFORM_PAD_START)) != 0)
		Choose();
	else
		return Opened;
	PageMake();
	return Opened;
}

extern "C" bool options_opened(void)
{
	return Opened;
}

extern "C" char options_button(uint32_t button)
{
	for (unsigned i = 0; i < Buttons; i++) {
		if (PLATFORM_PAD_A << Now.actions[i] == button)
			return "ABCXYZLR"[i];
	}
	return '?';
}

extern "C" const options_page_t *options_page(void)
{
	return &Page;
}

extern "C" bool options_lost(void)
{
	return Lost;
}
