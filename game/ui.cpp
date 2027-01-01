/**
 *    Name:         ui.cpp
 *    Description:  DevilutionX's panels drawn on plain 8 bit surfaces that somebody else puts on the screen.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include "padart.h"
#include "ui.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>

#include <SDL3/SDL.h>

#include "automap.h"
#include "control/control.hpp"
#include "controls/plrctrls.h"
#include "cursor.h"
#include "diablo.h"
#include "diablo_msg.hpp"
#include "engine/load_cel.hpp"
#include "engine/load_clx.hpp"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "engine/render/text_render.hpp"
#include "inv.h"
#include "kept.h"
#include "items.h"
#include "lighting.h"
#include "levels/trigs.h"
#include "minitext.h"
#include "monster.h"
#include "objects.h"
#include "choices.h"
#include "inflate.h"
#include "language.h"
#include "pad.h"
#include "platform.h"
#include "panels/charpanel.hpp"
#include "panels/info_box.hpp"
#include "panels/quest_log.hpp"
#include "panels/spell_book.hpp"
#include "panels/spell_list.hpp"
#include "player.h"
#include "quests.h"
#include "stores.h"
#include "utils/clx_decode.hpp"
#include "utils/str_cat.hpp"

extern "C" {
ui_box ui_window_box;
ui_box ui_hud_box;
uint32_t ui_hud_cells[UI_HUD_H / 8][3];
uint32_t ui_tabs_cells[UI_TABS_H / 8][3];
uint8_t ui_black, ui_dark;
}

namespace devilution {

namespace {

constexpr int ScreenHeight = 480;
constexpr int PanelTop = 352;
constexpr int SideWidth = 320;
constexpr int CellsAcross = UI_WIDTH / 8;
constexpr int CellsDown = UI_HUD_H / 8;
constexpr int SmallIconWidth = 37;
constexpr int SmallIconHeight = 38;
constexpr int LargeIconSize = 56;
/* The belt's strip in the original's panel, which is all that UI.BIN has of it: where, and how wide. */
constexpr int BeltX = 205, BeltY = 21, BeltWidth = 232;
/* The held item at its biggest, 2 x 3 slots, with its outline. */
constexpr int CursorSaveSize = 58 * 86;

const uint8_t *Block;

/* One scratch for whatever is unpacked a picture at a time: an icon (after the icon its runs are copied from) or an item. */
alignas(4) uint8_t Scratch[8192];
int ScratchItem = -1;

uint32_t CellHash[CellsDown][CellsAcross];
uint8_t CursorSave[CursorSaveSize];

uint32_t Big(const uint8_t *at)
{
	return static_cast<uint32_t>(at[0]) << 24 | static_cast<uint32_t>(at[1]) << 16 | static_cast<uint32_t>(at[2]) << 8 | at[3];
}

/* The block's format is tools/packlogic.py's: names in order, so it is searched by halves. */
const uint8_t *Find(std::string_view name, size_t *size)
{
	if (Block == nullptr)
		return nullptr;
	uint32_t low = 0, high = Big(Block);
	while (low < high) {
		const uint32_t middle = (low + high) / 2;
		const uint8_t *entry = Block + 4 + middle * 12;
		const char *one = reinterpret_cast<const char *>(Block + Big(entry));
		int order = 0;
		for (size_t i = 0; order == 0; i++) {
			char c = i < name.size() ? name[i] : '\0';
			if (c == '\\')
				c = '/';
			else if (c >= 'A' && c <= 'Z')
				c += 'a' - 'A';
			order = static_cast<unsigned char>(c) - static_cast<unsigned char>(one[i]);
			if (c == '\0')
				break;
		}
		if (order == 0) {
			if (size != nullptr)
				*size = Big(entry + 8);
			return Block + Big(entry + 4);
		}
		if (order < 0)
			high = middle;
		else
			low = middle + 1;
	}
	return nullptr;
}

/* LZ4's blocks into the scratch: what is unpacked at each redraw (a side panel's background), which is why it isn't
 * deflate. The scratch keeps the last 8192 dots, as far back as tools/packui.py lets a match reach, and each row of `width` that is
 * whole goes to `row`. */
constexpr uint32_t ScratchSize = 8192;

template <typename F>
__attribute__((optimize("O2"))) void Unpack(const char *name, uint32_t width, F row)
{
	size_t size;
	const uint8_t *in = Find(name, &size);
	if (in == nullptr)
		return;
	const uint8_t *const end = in + size;
	/* `out` and `whole` count all the dots, not the scratch's: what is out, and where the first row not given yet begins. */
	uint32_t out = 0, whole = 0;
	ScratchItem = -1;
	const auto longer = [&in](uint32_t length) __attribute__((always_inline)) {
		uint8_t more;
		do {
			more = *in++;
			length += more;
		} while (more == 255);
		return length;
	};
	/* The rows go out before the scratch comes round to them: a piece is cut at the scratch's end, and at a row's length. There are
	 * 11,000 pieces in a panel, of some 10 dots each: a call for each one cost as much as its dots. */
	const auto copy = [&](const uint8_t *from, uint32_t length) __attribute__((always_inline)) {
		uint8_t *to = Scratch + out % ScratchSize;
		out += length;
		/* A dot at a time, as a match may read what it has just written. */
		do {
			*to++ = *from++;
		} while (--length != 0);
		while (out - whole >= width) {
			row(whole % ScratchSize);
			whole += width;
		}
	};
	while (in < end) {
		const uint8_t token = *in++;
		uint32_t length = token >> 4;
		if (length != 0) {
			if (length == 15)
				length = longer(length);
			do {
				const uint32_t room = ScratchSize - out % ScratchSize;
				uint32_t run = length;
				if (run > room)
					run = room;
				if (run > width)
					run = width;
				copy(in, run);
				in += run;
				length -= run;
			} while (length != 0);
		}
		if (in >= end)
			break;
		const uint32_t back = in[0] | in[1] << 8;
		in += 2;
		length = token & 15;
		if (length == 15)
			length = longer(length);
		length += 4;
		do {
			const uint32_t from = (out - back) % ScratchSize, room = ScratchSize - std::max(from, out % ScratchSize);
			uint32_t run = length;
			if (run > room)
				run = room;
			if (run > width)
				run = width;
			copy(Scratch + from, run);
			length -= run;
		} while (length != 0);
	}
}

/* The window is the VDP1's memory, where a dot at a time or a match read back took a third of a second a panel: whole rows go there. */
__attribute__((optimize("O2"))) void UnpackSide(const char *name, uint8_t *dots)
{
	Unpack(name, SideWidth, [&dots](uint32_t at) {
		const uint32_t first = std::min<uint32_t>(SideWidth, ScratchSize - at);
		std::memcpy(dots, Scratch + at, first);
		std::memcpy(dots + first, Scratch, SideWidth - first);
		dots += UI_WIDTH;
	});
}

/* The surfaces: the SDL surfaces that DevilutionX draws on are made by hand, over memory that is somebody else's. */
SDL_Surface WindowDots, HudDots, PanelDots;

void SurfaceSet(SDL_Surface &surface, const uint8_t *dots, int w, int h)
{
	surface.w = w;
	surface.h = h;
	surface.pitch = w;
	surface.pixels = const_cast<uint8_t *>(dots);
}

Surface WindowSurface()
{
	return Surface(&WindowDots, SDL_Rect { 0, 0, UI_WIDTH, UI_WINDOW_H });
}

Surface HudSurface()
{
	return Surface(&HudDots, SDL_Rect { 0, 0, UI_WIDTH, UI_HUD_H });
}

/* From the original's screen to the HUD: its belt (205, 357) goes to (116, 26), and its spell (565, 416) to (56, 0). */
constexpr Displacement BeltShift = { 116 - BeltX, 26 - 357 }, SpellShift = { 56 - 565, 0 - 416 };

/* The screen's coordinates over the HUD's memory, for one part of it: what is drawn there may not go out of the HUD. */
Surface HudSurface(Displacement shift)
{
	return Surface(&HudDots, SDL_Rect { shift.deltaX, shift.deltaY, UI_WIDTH - shift.deltaX, UI_HUD_H - shift.deltaY });
}

struct Hash {
	uint32_t value = 2166136261u;
	void add(uint32_t more) { value = (value ^ more) * 16777619u; }
	void add(std::string_view text)
	{
		for (const char c : text)
			add(static_cast<uint8_t>(c));
	}
	void add(const Item &item)
	{
		if (item.isEmpty()) {
			add(0u);
			return;
		}
		add(static_cast<uint32_t>(item._iCurs));
		add(static_cast<uint32_t>(item._itype));
		add(item._iSeed);
		add(static_cast<uint32_t>(item._iMagical));
		add(static_cast<uint32_t>(item._iStatFlag));
		add(static_cast<uint32_t>(item._iIdentified));
		add(static_cast<uint32_t>(item._iDurability));
		add(static_cast<uint32_t>(item._iCharges));
		add(static_cast<uint32_t>(item._ivalue));
	}
};

/* A part of the screen, grown to cells of 8. */
struct Area {
	int x0 = UI_WIDTH, y0 = ScreenHeight, x1 = 0, y1 = 0;

	void add(int x, int y, int w, int h)
	{
		x0 = std::max(0, std::min(x0, x));
		y0 = std::max(0, std::min(y0, y));
		x1 = std::min(UI_WIDTH, std::max(x1, x + w));
		y1 = std::min(ScreenHeight, std::max(y1, y + h));
	}
	[[nodiscard]] ui_box box(int height) const
	{
		if (x1 <= x0 || std::min(y1, height) <= y0)
			return { 0, 0, 0, 0 };
		const int left = x0 & ~7, top = y0 & ~7;
		return { left, top, ((x1 + 7) & ~7) - left, ((std::min(y1, height) + 7) & ~7) - top };
	}
};

void Clear(uint8_t *dots, const ui_box &box)
{
	for (int y = 0; y < box.h; y++)
		std::memset(dots + (box.y + y) * UI_WIDTH + box.x, 0, box.w);
}

/* ---- the window ---- */

struct Drawn {
	uint32_t left, right, over, scroll;
	ui_box box;
	Area area;
} Window;

struct CursorState {
	uint32_t hash;
	ui_box box; /* In its buffer's coordinates, any place and size. */
	bool bottom;
} Cursor;

StringOrView SpellListInfo;
bool Messaging;
int MessageWidth, MessageHeight;

bool StoreShown()
{
	return IsPlayerInStore() && !qtextflag;
}

/* Where the surface that is being drawn on begins in the window: 0, or a band's first row. */
int WindowTop;

/* The character panel's lambdas clamp the player's stat points as they are read, and the logic must not see that. */
template <typename F>
void KeepingStatPoints(F &&draw)
{
	const int points = InspectPlayer->_pStatPts;
	draw();
	InspectPlayer->_pStatPts = points;
}

/* The pause's list has the screen for itself: the window under it is put away, and is drawn again when the game goes on. */
bool PauseListed()
{
	return PauseMode != 0 && !options_opened() && !AutomapActive && !MyPlayerIsDead;
}

uint32_t LeftSignature()
{
	Hash hash;
	if (PauseListed())
		return 0;
	if (CharFlag) {
		hash.add(1u);
		KeepingStatPoints([&hash]() {
			hash.add(ui_char_signature());
			hash.add(static_cast<uint32_t>(InspectPlayer->_pStatPts));
		});
	} else if (QuestLogIsOpen) {
		hash.add(2u);
		hash.add(static_cast<uint32_t>(ui_quest_selected()));
		for (const Quest &quest : Quests) {
			hash.add(static_cast<uint32_t>(quest._qactive));
			hash.add(static_cast<uint32_t>(quest._qlog));
		}
	} else {
		return 0;
	}
	return hash.value;
}

uint32_t RightSignature()
{
	Hash hash;
	if (PauseListed())
		return 0;
	const Player &player = *InspectPlayer;
	if (invflag) {
		hash.add(1u);
		for (const Item &item : player.InvBody)
			hash.add(item);
		for (int i = 0; i < InventoryGridCells; i++)
			hash.add(static_cast<uint32_t>(player.InvGrid[i]));
		for (int i = 0; i < player._pNumInv; i++)
			hash.add(player.InvList[i]);
		hash.add(static_cast<uint32_t>(pcursinvitem));
	} else if (SpellbookFlag) {
		hash.add(2u);
		hash.add(static_cast<uint32_t>(SpellbookTab));
		hash.add(static_cast<uint32_t>(SpellBookLine));
		for (const uint64_t spells : { player._pMemSpells, player._pISpells, player._pAblSpells }) {
			hash.add(static_cast<uint32_t>(spells));
			hash.add(static_cast<uint32_t>(spells >> 32));
		}
		hash.add(static_cast<uint32_t>(player._pRSpell));
		hash.add(static_cast<uint32_t>(player._pRSplType));
		for (const uint8_t level : player._pSplLvl)
			hash.add(level);
		hash.add(player._pMagic);
		hash.add(player._pISplLvlAdd);
		hash.add(player._pIFlags == ItemSpecialEffect::None ? 0u : static_cast<uint32_t>(player._pIFlags));
		hash.add(player.getCharacterLevel());
		hash.add(player.InvBody[INVLOC_HAND_LEFT]);
	} else {
		return 0;
	}
	return hash.value;
}

bool LevelButtonShown()
{
	return ui_level_button();
}

int Durability(const Item &item)
{
	return item.isEmpty() || item._iDurability > 5 ? 0 : item._iDurability + 1;
}

bool DurabilityShown()
{
	const Player &player = *MyPlayer;
	return !(IsLeftPanelOpen() && IsRightPanelOpen())
	    && (Durability(player.InvBody[INVLOC_HEAD]) | Durability(player.InvBody[INVLOC_CHEST])
	           | Durability(player.InvBody[INVLOC_HAND_LEFT]) | Durability(player.InvBody[INVLOC_HAND_RIGHT]))
	    != 0;
}

/* What a window has in its lower part would lie under the large orbs. */
bool OrbsShown()
{
	return !IsLeftPanelOpen() && !IsRightPanelOpen() && !StoreShown() && !qtextflag && !SpellSelectFlag && !AutomapActive && !options_opened();
}

/* What the original puts in the window's lower corners goes over the orbs. */
constexpr int OrbsRaise = 72;

/* All that isn't one of the two side panels: it may lie over them, so any change of it redraws the window. */
uint32_t OverSignature()
{
	Hash hash;
	bool any = false;
	const auto add = [&](uint32_t which, uint32_t what) {
		any = true;
		hash.add(which);
		hash.add(what);
	};
	if (StoreShown()) {
		add(1, static_cast<uint32_t>(ActiveStore));
		add(2, static_cast<uint32_t>(CurrentTextLine));
		add(3, static_cast<uint32_t>(ScrollPos));
		add(4, static_cast<uint32_t>(MyPlayer->_pGold));
		add(5, ui_store_full());
	}
	if (ShowUniqueItemInfoBox && invflag)
		add(6, static_cast<uint32_t>(pcursinvitem));
	if (LevelButtonShown())
		add(7, LevelButtonDown | (OrbsShown() ? 2 : 0));
	if (DurabilityShown()) {
		const Player &player = *MyPlayer;
		add(8, Durability(player.InvBody[INVLOC_HEAD]) | Durability(player.InvBody[INVLOC_CHEST]) << 4
		        | Durability(player.InvBody[INVLOC_HAND_LEFT]) << 8 | Durability(player.InvBody[INVLOC_HAND_RIGHT]) << 12
		        | (IsRightPanelOpen() ? 1u << 16 : 0) | (OrbsShown() ? 1u << 17 : 0));
	}
	if (qtextflag)
		add(9, ui_qtext_id());
	if (SpellSelectFlag) {
		add(10, static_cast<uint32_t>(MousePosition.x << 16 | MousePosition.y));
		const Player &player = *MyPlayer;
		add(11, static_cast<uint32_t>(player._pMemSpells ^ player._pAblSpells ^ player._pScrlSpells ^ player._pISpells));
		add(12, static_cast<uint32_t>(player._pMana.raw()));
	}
	int width, height;
	if (const char *text = ui_msg_poll(&width, &height); text != nullptr) {
		Messaging = true;
		MessageWidth = std::min(width, UI_WIDTH);
		MessageHeight = std::min(height, UI_WINDOW_H);
		any = true;
		hash.add(std::string_view(text));
	} else {
		Messaging = false;
	}
	if (MyPlayerIsDead)
		add(13, 1);
	if (AutomapActive)
		add(17, static_cast<uint32_t>(AutomapOffset.deltaX << 16 ^ (AutomapOffset.deltaY & 0xFFFF)));
	if (PauseMode != 0) {
		add(14, options_opened());
		add(15, options_lost());
		if (options_opened()) {
			const options_page_t &page = *options_page();
			add(16, page.count);
			hash.add(std::string_view(page.heading));
		}
	}
	return any ? hash.value | 1 : 0;
}

/* The lines that the pad goes through in the pause are apart from the rest: a step changes two of them, and the window isn't made anew. */
constexpr int PauseTop = 142, PausePitch = 27;
constexpr int OptionsPitch = 25, OptionsHeadingHeight = 34;

struct PauseRows {
	uint32_t hash[OPTIONS_ROWS];
	int16_t y[OPTIONS_ROWS];
	unsigned count;
} Rows;

int OptionsTop(const options_page_t &page)
{
	return 177 - (OptionsHeadingHeight + static_cast<int>(page.count - 1) * OptionsPitch) / 2;
}

/* The pad of the CONTROLS page, in the middle of its keys' lines. */
constexpr int PadLeft = 32;
OptionalOwnedClxSpriteList PadArt;

int PadTop(const options_page_t &page)
{
	return OptionsTop(page) + OptionsHeadingHeight + (static_cast<int>(PADART_KEYS - 1) * OptionsPitch - PADART_HEIGHT) / 2;
}

PauseRows RowsNow()
{
	PauseRows rows = {};
	if (PauseMode == 0 || AutomapActive || MyPlayerIsDead)
		return rows;
	if (!options_opened()) {
		static_assert(PauseCount <= OPTIONS_ROWS);
		rows.count = PauseCount;
		for (int i = 0; i < PauseCount; i++) {
			rows.y[i] = static_cast<int16_t>(PauseTop + i * PausePitch);
			rows.hash[i] = PauseChoice == i;
		}
		return rows;
	}
	const options_page_t &page = *options_page();
	rows.count = page.count;
	for (unsigned i = 0; i < page.count; i++) {
		Hash hash;
		hash.add(i == page.chosen);
		hash.add(std::string_view(page.rows[i].label));
		if (page.rows[i].value != nullptr)
			hash.add(std::string_view(page.rows[i].value));
		rows.hash[i] = hash.value;
		rows.y[i] = static_cast<int16_t>(OptionsTop(page) + OptionsHeadingHeight + static_cast<int>(i) * OptionsPitch);
	}
	return rows;
}

void DrawLeft(uint8_t *dots, Area &area)
{
	if (PauseListed())
		return;
	const Surface out = WindowSurface();
	if (CharFlag) {
		UnpackSide("bg/char", dots);
		ui_char_words(out);
		KeepingStatPoints([&out]() { DrawChr(out); });
	} else if (QuestLogIsOpen) {
		UnpackSide("bg/quest", dots);
		/* The log picks the quest under the mouse, and here the pad's choice is the one. */
		const Point mouse = MousePosition;
		MousePosition = { -1, -1 };
		DrawQuestLog(out);
		MousePosition = mouse;
	} else {
		return;
	}
	area.add(0, 0, SideWidth, UI_WINDOW_H);
}

void DrawRight(uint8_t *dots, Area &area)
{
	if (PauseListed())
		return;
	const Surface out = WindowSurface();
	if (invflag) {
		UnpackSide("bg/inv", dots + SideWidth);
		DrawInv(out);
	} else if (SpellbookFlag) {
		UnpackSide("bg/spellbk", dots + SideWidth);
		DrawSpellBook(out);
	} else {
		return;
	}
	area.add(SideWidth, 0, SideWidth, UI_WINDOW_H);
}

/* The original's words ask for a mouse or a menu; here START takes the player back to town. */
void DeathText(const Surface &out)
{
	DrawString(out, _("You have died"), { { 0, 156 }, { UI_WIDTH, 0 } },
	    { .flags = UiFlags::FontSize42 | UiFlags::ColorGold | UiFlags::AlignCenter, .spacing = 2 });
	DrawString(out, _("Press START to restart in town."), { { 0, 208 }, { UI_WIDTH, 0 } },
	    { .flags = UiFlags::FontSize30 | UiFlags::ColorGold | UiFlags::AlignCenter, .spacing = 2 });
}

/* A line of the pause's, y its middle. */
void PauseLine(const Surface &out, std::string_view text, int x, int width, int y, UiFlags flags)
{
	DrawString(out, text, { { x, y - 13 - WindowTop }, { width, 0 } }, { .flags = flags | UiFlags::FontSize24, .spacing = 1 });
}

/* The game's own gold is darker than its white: what is chosen would be the one that is seen the least. */
constexpr UiFlags ColorOf(bool chosen) { return chosen ? UiFlags::ColorButtonface : UiFlags::ColorWhite; }

/* The same page as the title's, in the box of the quests' words. */
void DrawOptions(const Surface &out)
{
	const options_page_t &page = *options_page();
	/* As in game/title.c: the pad at the left, and the lines beside it. */
	const int Left = page.pad ? 324 : 56, Width = page.pad ? 280 : UI_WIDTH - 2 * Left;
	int y = OptionsTop(page);

	DrawQTextBack(out);
	DrawString(out, page.heading, { { 0, y - 15 - WindowTop }, { UI_WIDTH, 0 } }, { .flags = UiFlags::FontSize30 | UiFlags::ColorButtonface | UiFlags::AlignCenter });
	y += OptionsHeadingHeight;
	if (page.pad) {
		const int top = PadTop(page) - WindowTop;
		/* A sprite is put by its lowest row. */
		ClxDraw(out, { PadLeft, top + PADART_HEIGHT - 1 }, (*PadArt)[0]);
		if (page.chosen < PADART_KEYS) {
			const auto &lit = PADART_LIT[page.chosen];
			ClxDraw(out, { PadLeft + lit.x, top + lit.y + lit.height - 1 }, (*PadArt)[1 + page.chosen]);
		}
	}
	for (unsigned i = 0; i < page.count; i++, y += OptionsPitch) {
		const options_row_t &row = page.rows[i];
		const bool chosen = i == page.chosen;
		if (row.value == nullptr) {
			/* Beside the pad the longest one has no room for the marks. */
			PauseLine(out, chosen && !page.pad ? StrCat("> ", row.label, " <") : std::string(row.label), page.pad ? Left : 0, page.pad ? Width : UI_WIDTH, y,
			    ColorOf(chosen) | UiFlags::AlignCenter);
			continue;
		}
		PauseLine(out, row.label, Left, Width, y, ColorOf(chosen));
		PauseLine(out, chosen ? StrCat("< ", row.value, " >") : std::string(row.value), Left, Width, y, ColorOf(chosen) | UiFlags::AlignRight);
	}
}

void DrawPause(const Surface &out)
{
	const int section = SectionNow();

	DrawString(out, _("Pause"), { { 0, 40 - WindowTop }, { UI_WIDTH, 0 } },
	    { .flags = UiFlags::FontSize42 | UiFlags::ColorGold | UiFlags::AlignCenter, .spacing = 2 });
	if (const char *said = options_lost() ? "The options could not be kept" : GameSaveSaid(); said != nullptr)
		PauseLine(out, _(said), 0, UI_WIDTH, 108, UiFlags::ColorWhite | UiFlags::AlignCenter);
	for (int i = 0; i < PauseCount; i++) {
		const std::string_view text = language_text(i == PauseContinue ? "Continue" : i == PauseOptions ? "Options" : SectionNames[i - PauseSections]);
		const bool chosen = PauseChoice == i;
		/* The section that is open under the pause is lit too. */
		const UiFlags colour = !chosen && section >= 0 && i == PauseSections + section ? UiFlags::ColorYellow : ColorOf(chosen);
		PauseLine(out, chosen ? StrCat("> ", text, " <") : std::string(text), 0, UI_WIDTH, PauseTop + i * PausePitch, colour | UiFlags::AlignCenter);
	}
}

/* The map alone: the side panels are left out, and the original would put its middle beside them. */
void __attribute__((noinline)) MapPageDraw(const Surface &out)
{
	bool *const flags[] = { &invflag, &SpellbookFlag, &CharFlag, &QuestLogIsOpen };
	bool were[4];

	for (int i = 0; i < 4; i++) {
		were[i] = *flags[i];
		*flags[i] = false;
	}
	DrawAutomap(out);
	for (int i = 0; i < 4; i++)
		*flags[i] = were[i];
}

/* What `draw` draws between two rows of the window, a band at a time in other memory: the VDP1 goes on showing the window meanwhile, and
 * one that is cleared and drawn where it is shown blinks. False: there isn't the memory. */
bool BandsDraw(uint8_t *dots, int x0, int x1, int y0, int y1, void (*draw)(const Surface &out))
{
	constexpr int BandHeight = 32;
	uint8_t *const band = static_cast<uint8_t *>(std::malloc(UI_WIDTH * BandHeight));
	if (band == nullptr)
		return false;

	SDL_Surface surface = {};
	SurfaceSet(surface, band, UI_WIDTH, BandHeight);
	for (int top = y0; top < y1; top += BandHeight) {
		std::memset(band, 0, UI_WIDTH * BandHeight);
		WindowTop = top;
		draw(Surface(&surface, SDL_Rect { 0, 0, UI_WIDTH, BandHeight }));
		for (int y = 0; y < BandHeight && top + y < y1; y++)
			std::memcpy(dots + (top + y) * UI_WIDTH + x0, band + y * UI_WIDTH + x0, x1 - x0);
	}
	WindowTop = 0;
	std::free(band);
	return true;
}

/* The pause's lines that aren't what they were. False: the window has to be drawn whole, for something lies under them. */
bool RowsDraw(uint8_t *dots, const PauseRows &rows)
{
	constexpr int Above = 14, Below = 14;
	int y0 = UI_WINDOW_H, y1 = 0;

	for (unsigned i = 0; i < rows.count; i++) {
		if (rows.hash[i] == Rows.hash[i])
			continue;
		y0 = std::min(y0, rows.y[i] - Above);
		y1 = std::max(y1, rows.y[i] + Below);
		/* A key that is lit, or no longer, is on the pad too. */
		if (options_opened() && options_page()->pad && i < PADART_KEYS) {
			y0 = std::min(y0, PadTop(*options_page()) + PADART_LIT[i].y);
			y1 = std::max(y1, PadTop(*options_page()) + PADART_LIT[i].y + PADART_LIT[i].height);
		}
	}
	if (Messaging)
		return false;
	/* The options' box is opaque between these. */
	if (options_opened())
		return BandsDraw(dots, 32, 608, y0, y1, DrawOptions);
	if (SpellSelectFlag || IsPlayerInStore() || qtextflag)
		return false;
	return BandsDraw(dots, 0, UI_WIDTH, y0, y1, DrawPause);
}

void DrawOver(Area &area)
{
	const Surface out = WindowSurface();
	if (StoreShown()) {
		DrawSText(out);
		if (ui_store_full())
			area.add(24, 24, 592, 304);
		else
			area.add(344, 24, 272, 304);
	}
	if (ShowUniqueItemInfoBox && invflag) {
		DrawUniqueInfo(out);
		area.add(24, 24, 272, 304);
	}
	if (DurabilityShown()) {
		const int raised = OrbsShown() ? OrbsRaise : 0;
		DrawDurIcon(Surface(&WindowDots, SDL_Rect { 0, -raised, UI_WIDTH, UI_WINDOW_H + raised }));
		area.add(IsRightPanelOpen() ? 112 : 432, 296 - raised, 208, 40);
	}
	if (LevelButtonShown()) {
		/* 16 rows higher than the original's: the HUD's spell is over the window's last ones. */
		const int raised = 16 + (OrbsShown() ? OrbsRaise : 0);
		DrawLevelButton(Surface(&WindowDots, SDL_Rect { 0, -raised, UI_WIDTH, UI_WINDOW_H + raised }));
		area.add(0, 288 - raised, 120, 64);
	}
	if (qtextflag) {
		DrawQText(out);
		area.add(24, 24, 592, 304);
	}
	if (SpellSelectFlag) {
		DrawSpellList(out);
		SpellListInfo = InfoString.str().empty() ? StringOrView {} : StringOrView { std::string(InfoString.str()) };
		/* A name is centred under its icon and can be wider than it (the Spanish "Habilidad"). */
		constexpr int NameOut = 16;
		for (const SpellListItem &item : GetSpellListItems())
			area.add(item.location.x - NameOut, item.location.y - LargeIconSize, LargeIconSize + 2 * NameOut, LargeIconSize + 1);
	}
	if (Messaging) {
		DrawDiabloMsg(out);
		area.add((UI_WIDTH - MessageWidth) / 2, (UI_WINDOW_H - MessageHeight) / 2, MessageWidth, MessageHeight);
	}
	if (MyPlayerIsDead) {
		DeathText(out);
		area.add(0, 144, UI_WIDTH, 112);
	} else if (PauseMode != 0) {
		if (options_opened()) {
			DrawOptions(out);
			area.add(24, 24, 592, 304);
		} else {
			DrawPause(out);
			area.add(0, 32, UI_WIDTH, 304);
		}
	}
}

/* The quest text's lines alone, over the box's black: what a step of the scroll costs. */
void DrawScroll()
{
	const Surface out = WindowSurface();
	FillRect(out, 27, 49, 585, 260, ui_black);
	ui_qtext_content(out.subregionY(49, 260));
}

/* The sections' line as it was drawn: TabsNow()'s, or ~0, not at all. */
uint32_t Tabs = ~0u;
/* The sections' line as it was last drawn: only what is another now is drawn again. */
struct {
	bool drawn, spanish;
	uint32_t open;	/* bit i: section i is lit */
	char ends[2];
} Line;

/* ---- the cursor ---- */

struct CursorWanted {
	uint32_t hash;
	Point position; /* The sprite's bottom left, in its buffer. */
	ui_box box;
	bool bottom;
};

CursorWanted CursorNow()
{
	CursorWanted wanted {};
	if (pcurs <= CURSOR_NONE || qtextflag || PauseListed() || AutomapActive || IsPlayerInStore()
	    || !(invflag || pcurs == CURSOR_TELEPORT || (CharFlag && MyPlayer->_pStatPts > 0)))
		return wanted;
	const Size size = GetInvItemSize(pcurs);
	const Displacement offset = MyPlayer->HoldItem.isEmpty() ? Displacement { 0, 0 } : Displacement { size.width / 2, size.height / 2 };
	const Point corner = MousePosition - offset;
	wanted.bottom = MousePosition.y >= PanelTop;
	const Point shown = corner + (wanted.bottom ? BeltShift : Displacement { 0, 0 });
	wanted.position = shown + Displacement { 0, size.height - 1 };
	wanted.box = { shown.x - 1, shown.y - 1, size.width + 2, size.height + 2 };
	Hash hash;
	hash.add(static_cast<uint32_t>(pcurs));
	hash.add(static_cast<uint32_t>(corner.x << 16 ^ corner.y));
	hash.add(MyPlayer->HoldItem);
	wanted.hash = hash.value | 1;
	return wanted;
}

/* Copies what is under the cursor out of its buffer, or back. */
void CursorCopy(uint8_t *dots, const ui_box &box, int height, bool restore)
{
	uint8_t *save = CursorSave;
	for (int y = box.y; y < box.y + box.h; y++, save += box.w) {
		if (y < 0 || y >= height)
			continue;
		const int left = std::max(box.x, 0), right = std::min(box.x + box.w, UI_WIDTH);
		if (right <= left)
			continue;
		uint8_t *row = dots + y * UI_WIDTH + left;
		if (restore)
			std::memcpy(row, save + left - box.x, right - left);
		else
			std::memcpy(save + left - box.x, row, right - left);
	}
}

void CursorDraw(const CursorWanted &wanted)
{
	const Surface out = wanted.bottom ? HudSurface() : WindowSurface();
	const ClxSprite sprite = ui_item_sprite(pcurs);
	if (pcurs >= CURSOR_FIRSTITEM && !MyPlayer->HoldItem.isEmpty()) {
		ClxDrawOutline(out, GetOutlineColor(MyPlayer->HoldItem, true), wanted.position, sprite);
		DrawItem(MyPlayer->HoldItem, out, wanted.position, sprite);
	} else {
		ClxDraw(out, wanted.position, sprite);
	}
}

/* ---- the HUD ---- */

/* The parts of the HUD, in its own coordinates. With a window open its first rows lie over the window's last ones: only the spell and the
 * words' first line go so high. */
constexpr ui_box SpellArea = UI_SPELL_BOX;
constexpr ui_box LifeArea = { 16, 12, 36, 44 };
constexpr ui_box ManaArea = { 588, 12, 36, 44 };
constexpr ui_box HintArea = { 116, 11, 236, 14 };
constexpr ui_box BeltArea = UI_BELT_BOX;
constexpr ui_box InfoArea = UI_INFO_BOX;
/* The words' rows looked through in a frame. All of them with their drawing took 20 ms, and the walk stopped for a frame each time the hero
 * came near another monster; a name that comes three frames later isn't noticed. */
constexpr int InfoRows = 24;
/* UpdateHitPointPercentage's whole. */
constexpr int LifeWhole = 81;

struct Parts {
	uint32_t life, mana, belt, spell, info, infoAfter, hint;
	int infoRow;	/* the words' next row of dots to look through; none is left at InfoArea's end */
	bool drawn;
} Hud;

/* The rectangles drawn on in a call, one by one: the two ends at once are not a reason to look through the whole HUD. */
struct Touched {
	ui_box list[10];
	int count = 0;

	void add(const ui_box &box)
	{
		list[count++] = box;
	}
};

/* Which of the cells under `box` are no longer what they were. */
void CellsCheck(const uint8_t *dots, const ui_box &box, Area &changed)
{
	if (box.w <= 0 || box.h <= 0)
		return;
	const int x0 = std::max(box.x, 0) / 8, x1 = (std::min(box.x + box.w, UI_WIDTH) + 7) / 8;
	const int y0 = std::max(box.y, 0) / 8, y1 = (std::min(box.y + box.h, UI_HUD_H) + 7) / 8;
	for (int cy = y0; cy < y1; cy++) {
		for (int cx = x0; cx < x1; cx++) {
			/* Four dots at once: byte by byte, a line of text took the SH-2 more than a frame. The halves change places so that no
			 * bit stays at the top, where the product takes it nowhere. */
			const uint32_t *row = reinterpret_cast<const uint32_t *>(dots + cy * 8 * UI_WIDTH + cx * 8);
			uint32_t hash = 2166136261u;
			for (int y = 0; y < 8; y++, row += UI_WIDTH / 4) {
				hash = (hash ^ row[0]) * 16777619u;
				hash = ((hash << 16 | hash >> 16) ^ row[1]) * 16777619u;
				hash = hash << 16 | hash >> 16;
			}
			if (hash != CellHash[cy][cx]) {
				CellHash[cy][cx] = hash;
				ui_hud_cells[cy][cx >> 5] |= 1u << (cx & 31);
				changed.add(cx * 8, cy * 8, 8, 8);
			}
		}
	}
}

/* What an orb's picture is made of, in tools/orbs.py's file: it full, its first rows with nothing in it, and the colours of the liquid's
 * edge. */
struct OrbArt {
	const uint8_t *full, *empty, *edge;
	int width, height, rows;
};

/* Orb 0 is the life's and 1 the mana's. `full` is NULL without the file. */
OrbArt OrbFind(int orb, bool small)
{
	constexpr int Large = UI_ORB_WIDTH * (UI_ORB_HEIGHT + UI_ORB_ROWS), Small = UI_ORB_SMALL_WIDTH * (UI_ORB_SMALL_HEIGHT + UI_ORB_SMALL_ROWS);
	const uint8_t *const art = Find("orbs", nullptr);
	if (art == nullptr)
		return {};
	const uint8_t *const edge = art + 2 * (Large + Small);
	if (small) {
		const uint8_t *const full = art + 2 * Large + orb * Small;
		return { full, full + UI_ORB_SMALL_WIDTH * UI_ORB_SMALL_HEIGHT, edge, UI_ORB_SMALL_WIDTH, UI_ORB_SMALL_HEIGHT, UI_ORB_SMALL_ROWS };
	}
	const uint8_t *const full = art + orb * Large;
	return { full, full + UI_ORB_WIDTH * UI_ORB_HEIGHT, edge, UI_ORB_WIDTH, UI_ORB_HEIGHT, UI_ORB_ROWS };
}

/* How many rows have something: a little for as long as there is anything, or the statue's head would hide it. */
int OrbLevel(const OrbArt &art, uint32_t value)
{
	return value == 0 ? 0 : std::clamp(static_cast<int>(value) * art.rows / LifeWhole, (art.rows + 11) / 12, art.rows);
}

/* The picture's rows from `first` to `last`, with its first `level` rows from below full. */
void OrbRowsDraw(uint8_t *dots, int pitch, const OrbArt &art, int level, int first, int last)
{
	const int top = art.rows - level;
	for (int y = first; y <= last; y++) {
		uint8_t *const to = dots + y * pitch;
		const uint8_t *const with = art.full + y * art.width, *const without = art.empty + y * art.width;
		std::memcpy(to, y < top ? without : with, art.width);
		if (y != top || top == 0 || y >= art.rows)
			continue;
		for (int x = 0; x < art.width; x++) {
			if (with[x] != without[x])
				to[x] = art.edge[with[x]];
		}
	}
}

/* The small one, in the HUD. */
void OrbDraw(uint8_t *dots, const ui_box &box, int orb, uint32_t value)
{
	static_assert(LifeArea.w == UI_ORB_SMALL_WIDTH && LifeArea.h == UI_ORB_SMALL_HEIGHT && ManaArea.w == LifeArea.w && ManaArea.h == LifeArea.h);
	const OrbArt art = OrbFind(orb, true);
	if (art.full != nullptr)
		OrbRowsDraw(dots + box.y * UI_WIDTH + box.x, UI_WIDTH, art, OrbLevel(art, value), 0, art.height - 1);
}

uint32_t LifeNow()
{
	const auto before = MyPlayer->_pHPPer;
	MyPlayer->UpdateHitPointPercentage();
	const uint32_t value = MyPlayer->_pHPPer;
	MyPlayer->_pHPPer = before;
	return value;
}

uint32_t ManaNow()
{
	const auto before = MyPlayer->_pManaPer;
	MyPlayer->UpdateManaPercentage();
	const uint32_t value = MyPlayer->_pManaPer;
	MyPlayer->_pManaPer = before;
	return value;
}

/* What the buttons do in what is open, by the letters that the player has given them. */
const char *HintNow()
{
	static char hint[64];
	const char *what = nullptr;
	char last = options_button(PLATFORM_PAD_B);

	/* The pause and its map have the pad's own letters. */
	if (AutomapActive) {
		std::snprintf(hint, sizeof(hint), language_text("%c + START: over the game  %c: close"), options_button(PLATFORM_PAD_L), 'B');
		return hint;
	}
	if (PauseMode != 0 || MyPlayerIsDead || IsPlayerInStore() || qtextflag)
		return "";
	if (invflag) {
		std::snprintf(hint, sizeof(hint), language_text("%c: take  %c: use  %c: close"), options_button(PLATFORM_PAD_A), last, options_button(PLATFORM_PAD_Z));
		return hint;
	}
	if (CharFlag) {
		if (MyPlayer->_pStatPts > 0)
			std::snprintf(hint, sizeof(hint), language_text("%c: add  %c: inventory  %c: close"), options_button(PLATFORM_PAD_A), options_button(PLATFORM_PAD_Z), last);
		else
			std::snprintf(hint, sizeof(hint), language_text("%c: inventory  %c: close"), options_button(PLATFORM_PAD_Z), last);
		return hint;
	}
	if (SpellbookFlag)
		what = "%c: ready  %c: close";
	else if (QuestLogIsOpen)
		what = "%c: read  %c: close";
	else
		return "";
	std::snprintf(hint, sizeof(hint), language_text(what), options_button(PLATFORM_PAD_A), last);
	return hint;
}

uint32_t BeltSignature()
{
	Hash hash;
	for (const Item &item : MyPlayer->SpdList)
		hash.add(item);
	hash.add(invflag && pcursinvitem >= INVITEM_BELT_FIRST && pcursinvitem <= INVITEM_BELT_LAST ? static_cast<uint32_t>(pcursinvitem) : 0u);
	return hash.value;
}

uint32_t SpellSignature()
{
	const Player &player = *MyPlayer;
	Hash hash;
	hash.add(static_cast<uint32_t>(player._pRSpell));
	hash.add(static_cast<uint32_t>(player._pRSplType));
	hash.add(static_cast<uint32_t>(player._pMana.raw()));
	hash.add(leveltype == DTYPE_TOWN);
	hash.add(player.InvBody[INVLOC_HAND_LEFT]);
	for (const uint8_t level : player._pSplLvl)
		hash.add(level);
	return hash.value;
}

uint32_t InfoSignature()
{
	Hash hash;
	hash.add(InfoString.str());
	hash.add(static_cast<uint32_t>(InfoColor));
	hash.add(static_cast<uint32_t>(pcursmonst));
	hash.add(static_cast<uint32_t>(pcursitem));
	hash.add(static_cast<uint32_t>(pcursinvitem));
	hash.add(ObjectUnderCursor == nullptr ? 0u : static_cast<uint32_t>(ObjectUnderCursor - Objects) + 1);
	hash.add(static_cast<uint32_t>(pcurs));
	hash.add(trigflag);
	hash.add(SpellSelectFlag);
	hash.add(MyPlayer->HoldItem);
	hash.add(AutomapActive);
	return hash.value;
}

uint32_t HudDraw(uint8_t *dots, const CursorWanted &cursor, bool cursorMoved)
{
	Touched touched;
	const bool all = !Hud.drawn;
	Hud.drawn = true;

	const uint32_t life = LifeNow(), mana = ManaNow(), belt = BeltSignature(), spell = SpellSignature();
	if (SpellSelectFlag)
		InfoString = SpellListInfo.str().empty() ? StringOrView {} : StringOrView { std::string_view(SpellListInfo.str()) };
	const uint32_t info = InfoSignature();
	const bool infoChanged = info != Hud.info && info != Hud.infoAfter;
	const char *const hint = HintNow();
	Hash hintHash;
	hintHash.add(std::string_view(hint));

	if (cursorMoved && Cursor.hash != 0 && Cursor.bottom)
		touched.add(Cursor.box);
	if (all) {
		constexpr ui_box Whole = { 0, 0, UI_WIDTH, UI_HUD_H };
		Clear(dots, Whole);
		touched.add(Whole);
		std::memset(CellHash, 0, sizeof(CellHash));
	}

	const Surface out = HudSurface();
	if (all || infoChanged) {
		Clear(dots, InfoArea);
		if (!AutomapActive)
			DrawInfoBox(out);
		Hud.info = info;
		Hud.infoAfter = InfoSignature();
		Hud.infoRow = all ? InfoArea.h : 0;
	} else if (Hud.infoRow < InfoArea.h) {
		touched.add({ InfoArea.x, InfoArea.y + Hud.infoRow, InfoArea.w, std::min(InfoRows, InfoArea.h - Hud.infoRow) });
		Hud.infoRow += InfoRows;
	}
	if (all || life != Hud.life) {
		OrbDraw(dots, LifeArea, 0, life);
		touched.add(LifeArea);
	}
	if (all || mana != Hud.mana) {
		OrbDraw(dots, ManaArea, 1, mana);
		touched.add(ManaArea);
	}
	/* The original's code draws the belt and the spell at its panel's places. */
	if (all || belt != Hud.belt) {
		DrawInvBelt(HudSurface(BeltShift));
		touched.add(BeltArea);
	}
	if (all || spell != Hud.spell) {
		Clear(dots, SpellArea);
		DrawSpell(HudSurface(SpellShift));
		touched.add(SpellArea);
	}
	if (all || hintHash.value != Hud.hint) {
		Clear(dots, HintArea);
		DrawString(out, hint, { { HintArea.x + 1, HintArea.y + 1 }, { HintArea.w - 2, HintArea.h - 2 } },
		    { .flags = UiFlags::ColorWhite | UiFlags::Outlined | UiFlags::KerningFitSpacing });
		touched.add(HintArea);
	}
	Hud.life = life;
	Hud.mana = mana;
	Hud.belt = belt;
	Hud.spell = spell;
	Hud.hint = hintHash.value;
	if (cursor.hash != 0 && cursor.bottom) {
		CursorCopy(dots, cursor.box, UI_HUD_H, false);
		CursorDraw(cursor);
		if (cursorMoved)
			touched.add(cursor.box);
	}

	Area changed;
	std::memset(ui_hud_cells, 0, sizeof(ui_hud_cells));
	for (int i = 0; i < touched.count; i++)
		CellsCheck(dots, touched.list[i], changed);
	ui_hud_box = changed.box(UI_HUD_H);
	return ui_hud_box.w != 0 ? UI_HUD : 0;
}

} // namespace

/* ---- what the copies of DevilutionX's files call ---- */

const uint8_t *ui_file(std::string_view path, size_t *size)
{
	return Find(path, size);
}

/* In the middle of the belt's rows, and what doesn't fit in them goes up: the window's last rows are the last to be covered. */
Rectangle ui_info_box(int height)
{
	const int bottom = BeltArea.y + BeltArea.h;
	const int top = height <= BeltArea.h ? BeltArea.y + (BeltArea.h - height) / 2 : std::max(1, bottom - height);
	return { { InfoArea.x + 1, top }, { InfoArea.w - 2, height } };
}

ClxSprite ui_item_sprite(int cursId)
{
	/* A picture that UI.BIN doesn't have is one dot of nothing. */
	static const uint8_t Nothing[] = { 6, 0, 1, 0, 1, 0, 1 };
	const uint8_t *items = Find("items", nullptr);
	if (items == nullptr || cursId < 0 || static_cast<uint32_t>(cursId) >= Big(items))
		return ClxSprite { Nothing, sizeof(Nothing) };
	const uint32_t start = Big(items + 4 + cursId * 4), stop = Big(items + 8 + cursId * 4);
	if (stop == start)
		return ClxSprite { Nothing, sizeof(Nothing) };
	const uint8_t *packed = items + start;
	const uint32_t size = packed[0] << 8 | packed[1];
	if (ScratchItem != cursId) {
		inflate(packed + 2, Scratch);
		ScratchItem = cursId;
		/* The outlines are remembered by the sprite's place, and every item's is this one. */
		ClearClxDrawCache();
	}
	return ClxSprite { Scratch, size };
}

void ui_icon_draw(const Surface &out, Point position, int frame, bool large, const uint8_t *trn)
{
	const uint8_t *icons = Find(large ? "icons/large" : "icons/small", nullptr);
	if (icons == nullptr)
		return;
	const int width = large ? LargeIconSize : SmallIconWidth;
	const int height = large ? LargeIconSize : SmallIconHeight;
	const uint32_t count = Big(icons);
	if (static_cast<uint32_t>(frame) >= count)
		return;
	/* After the count and the places: the frame the others are packed against, as it is. */
	const uint8_t *base = icons + 4 + (count + 1) * 4;
	const uint8_t *packed = icons + Big(icons + 4 + frame * 4);
	if (Big(icons + 8 + frame * 4) == Big(icons + 4 + frame * 4))
		return;
	std::memcpy(Scratch, base, width * height);
	inflate(packed, Scratch + width * height);
	ScratchItem = -1;

	const uint8_t *dot = Scratch + width * height;
	for (int y = position.y - height + 1; y <= position.y; y++) {
		for (int x = 0; x < width; x++, dot++) {
			const Point at { position.x + x, y };
			if (*dot != 0 && out.InBounds(at))
				out[at] = trn[*dot] == 0 ? ui_black : trn[*dot] == 254 ? ui_dark : trn[*dot];
		}
	}
}

/* Every other dot of a sprite, where the original blends it with what is under: the two handed weapon's ghost. */
void ui_draw_checker(const Surface &out, Point position, ClxSprite clx)
{
	const uint8_t *src = clx.pixelData();
	const uint8_t *end = src + clx.pixelDataSize();
	const int width = clx.width();
	int x = 0, y = position.y;
	while (src < end) {
		const uint8_t control = *src++;
		int length;
		const uint8_t *dots = nullptr;
		uint8_t fill = 0;
		if (!IsClxOpaque(control)) {
			length = control;
		} else if (IsClxOpaqueFill(control)) {
			length = GetClxOpaqueFillWidth(control);
			fill = *src++;
		} else {
			length = GetClxOpaquePixelsWidth(control);
			dots = src;
			src += length;
		}
		for (int i = 0; i < length; i++) {
			const Point at { position.x + x, y };
			if (IsClxOpaque(control) && ((at.x + at.y) & 1) == 0 && out.InBounds(at))
				out[at] = dots != nullptr ? dots[i] : fill;
			if (++x == width) {
				x = 0;
				y--;
			}
		}
	}
}

/* ---- primitive_render.cpp's, without the 64 KB of blending: a half transparent black is black ---- */

void FillRect(const Surface &out, int x, int y, int width, int height, uint8_t colorIndex)
{
	for (int row = std::max(y, 0); row < std::min(y + height, out.h()); row++) {
		const int left = std::max(x, 0), right = std::min(x + width, out.w());
		if (right > left)
			std::memset(out.at(left, row), colorIndex, right - left);
	}
}

void DrawHorizontalLine(const Surface &out, Point from, int width, std::uint8_t colorIndex)
{
	FillRect(out, from.x, from.y, width, 1, colorIndex);
}

void UnsafeDrawHorizontalLine(const Surface &out, Point from, int width, std::uint8_t colorIndex)
{
	FillRect(out, from.x, from.y, width, 1, colorIndex);
}

void DrawVerticalLine(const Surface &out, Point from, int height, std::uint8_t colorIndex)
{
	FillRect(out, from.x, from.y, 1, height, colorIndex);
}

void UnsafeDrawVerticalLine(const Surface &out, Point from, int height, std::uint8_t colorIndex)
{
	FillRect(out, from.x, from.y, 1, height, colorIndex);
}

void DrawHalfTransparentRectTo(const Surface &out, int sx, int sy, int width, int height)
{
	FillRect(out, sx, sy, width, height, ui_black);
}

void DrawHalfTransparentRectTo(const Surface &out, int sx, int sy, int width, int height, uint8_t color)
{
	FillRect(out, sx, sy, width, height, color);
}

void DrawHalfTransparentHorizontalLine(const Surface &out, Point from, int width, uint8_t colorIndex)
{
	FillRect(out, from.x, from.y, width, 1, colorIndex);
}

void DrawHalfTransparentVerticalLine(const Surface &out, Point from, int height, uint8_t colorIndex)
{
	FillRect(out, from.x, from.y, 1, height, colorIndex);
}

void SetHalfTransparentPixel(const Surface &out, Point position, uint8_t color)
{
	out.SetPixel(position, color);
}

void UnsafeDrawBorder2px(const Surface &out, Rectangle rect, uint8_t color)
{
	const int x = rect.position.x, y = rect.position.y, w = rect.size.width, h = rect.size.height;
	FillRect(out, x, y, w, 2, color);
	FillRect(out, x, y + h - 2, w, 2, color);
	FillRect(out, x, y, 2, h, color);
	FillRect(out, x + w - 2, y, 2, h, color);
}

/* display.cpp's: the original's screen, not moved. */
const Rectangle &GetUIRectangle()
{
	static Rectangle Rect { { 0, 0 }, { UI_WIDTH, ScreenHeight } };
	Rect.position.y = -WindowTop;
	return Rect;
}

int ui_window_top()
{
	return WindowTop;
}

} // namespace devilution

using namespace devilution;

extern "C" void ui_start(const uint8_t *assets)
{
	Block = assets;
	const uint8_t *black = Find("black", nullptr);
	ui_black = black != nullptr ? black[0] : 0;
	ui_dark = black != nullptr ? black[1] : 0;

	SurfaceSet(HudDots, nullptr, UI_WIDTH, UI_HUD_H);
	/* DrawInvBelt takes its strip from the panel's picture, by its place there: only that one is behind it. */
	SurfaceSet(PanelDots, Find("belt", nullptr) - BeltY * BeltWidth - BeltX, UI_WIDTH, 144);
	PanelDots.pitch = BeltWidth;
	BottomBuffer.emplace(SDLSurfaceUniquePtr { &PanelDots });

	/* All of these are read where they are (engine/load_clx.cpp). */
	pChrButtons = LoadClx("data\\charbut.clx");
	pQLogCel = LoadClx("data\\dot.clx");
	PadArt = LoadClx("data\\pad.clx");
	ui_char_background();
	ui_dur_icons_load();
	LoadSmallSelectionSpinner();
	InitInfoBoxGfx();
	InitQuestText();
	(void)InitSpellBook();
	if (const uint8_t *infra = Find("plrgfx/infra.trn", nullptr))
		std::memcpy(InfravisionTable.data(), infra, InfravisionTable.size());
}

/* The large orbs' levels as they were drawn, and -1 when nothing of the picture is there. */
static int OrbLevels[2] = { -1, -1 };

extern "C" bool ui_orbs_shown(void)
{
	return OrbsShown();
}

extern "C" bool ui_orbs_alone(void)
{
	return PauseListed();
}

extern "C" void ui_orbs_lost(void)
{
	OrbLevels[0] = OrbLevels[1] = -1;
}

extern "C" void ui_orbs_draw(uint8_t *life, uint8_t *mana)
{
	for (int orb = 0; orb < 2; orb++) {
		const OrbArt art = OrbFind(orb, false);
		if (art.full == nullptr)
			return;
		const int level = OrbLevel(art, orb == 0 ? LifeNow() : ManaNow()), before = OrbLevels[orb];
		if (level == before)
			continue;
		OrbLevels[orb] = level;
		/* From the higher of the two edges to the lower one, itself with it. */
		const int first = before < 0 ? 0 : art.rows - std::max(level, before), last = before < 0 ? art.height - 1 : art.rows - std::min(level, before);
		OrbRowsDraw(orb == 0 ? life : mana, art.width, art, level, first, last);
	}
}

/* The window's dots are all 0 again, whatever was open: it is drawn anew. */
extern "C" void ui_window_lost(void)
{
	Window = {};
	Tabs = ~0u;
	Line.drawn = false;
	if (!Cursor.bottom)
		Cursor = {};
}

static int SectionShown()
{
	return PauseListed() ? -1 : SectionNow();
}

/* The character can be open beside the inventory. */
static bool SectionOpened(int section)
{
	return section == SectionNow() || (section == SectionCharacter && SectionNow() == SectionInventory && CharFlag);
}

/* What is open, by its section, in the language it is in; 0, nothing. */
static uint32_t TabsNow()
{
	const int section = SectionShown();
	return section < 0 ? 0 : 1u + static_cast<uint32_t>(section) + (language_spanish() ? 16u : 0u) + (SectionOpened(SectionCharacter) ? 32u : 0u);
}

extern "C" bool ui_tabs_shown(void)
{
	return SectionShown() >= 0;
}

/* The sections in the order that the two buttons at the ends go through them; the open one is the one that is lit. */
extern "C" void ui_tabs_draw(uint8_t *dots)
{
	constexpr int Left = 40, Pitch = 112, Width = 108;
	SDL_Surface surface = {};
	const int section = SectionNow();
	const auto text = [](const Surface &out, std::string_view words, int x, int width, UiFlags flags) {
		DrawString(out, words, { { x, 0 }, { width, UI_TABS_H } }, { .flags = flags | UiFlags::AlignCenter | UiFlags::VerticalCenter | UiFlags::KerningFitSpacing });
	};

	std::memset(ui_tabs_cells, 0, sizeof(ui_tabs_cells));
	/* Whole cells: what is in them is drawn from nothing, and sent. */
	const auto part = [dots](int x, int width) {
		Clear(dots, { x, 0, width, UI_TABS_H });
		for (auto &row : ui_tabs_cells) {
			for (int cell = x / 8; cell < (x + width) / 8; cell++)
				row[cell >> 5] |= 1u << (cell & 31);
		}
	};
	SurfaceSet(surface, dots, UI_WIDTH, UI_TABS_H);
	const Surface out(&surface);
	const char ends[] = { section == SectionMap ? 'L' : options_button(PLATFORM_PAD_L), section == SectionMap ? 'R' : options_button(PLATFORM_PAD_R) };
	const bool all = !Line.drawn || Line.spanish != language_spanish();
	for (int i = 0; i < 2; i++) {
		if (!all && ends[i] == Line.ends[i])
			continue;
		const int x = i == 0 ? 16 : Left + SectionCount * Pitch;
		part(x, 24);
		text(out, std::string_view(&ends[i], 1), x + i * 4, 20, UiFlags::ColorWhite | UiFlags::Outlined);
	}
	for (int i = 0; i < SectionCount; i++) {
		const int x = Left + i * Pitch;
		const bool open = SectionOpened(i);
		if (!all && open == ((Line.open >> i & 1) != 0))
			continue;
		Line.open = (Line.open & ~(1u << i)) | (open ? 1u << i : 0u);
		part(x, Pitch);
		FillRect(out, x, 0, Width, UI_TABS_H, ui_black);
		FillRect(out, x + 2, 2, Width - 4, UI_TABS_H - 4, open ? PAL16_YELLOW + 11 : ui_black);
		UnsafeDrawBorder2px(out, { { x, 0 }, { Width, UI_TABS_H } }, PAL16_YELLOW + (open ? 2 : 12));
		text(out, language_text(SectionNames[i]), x + 4, Width - 8, open ? UiFlags::ColorWhite : UiFlags::ColorGold);
	}
	Line = { true, language_spanish(), Line.open, { ends[0], ends[1] } };
}

extern "C" uint32_t ui_draw(uint8_t *window, uint8_t *hud)
{
	uint32_t drawn = 0;
	/* Everything has words. */
	static bool spanish;
	if (spanish != language_spanish()) {
		spanish = !spanish;
		Hud.drawn = false;
		Window.over = ~0u;
	}
	SurfaceSet(WindowDots, window, UI_WIDTH, UI_WINDOW_H);
	SurfaceSet(HudDots, hud, UI_WIDTH, UI_HUD_H);

	const CursorWanted cursor = CursorNow();
	const uint32_t left = LeftSignature(), right = RightSignature(), over = OverSignature();
	const uint32_t scroll = qtextflag ? static_cast<uint32_t>(ui_qtext_scroll()) : 0;

	/* A message over a scrolling text is drawn over it again. */
	const PauseRows rows = RowsNow();
	const bool stepped = over == Window.over && left == Window.left && right == Window.right && rows.count == Rows.count
	    && std::memcmp(rows.hash, Rows.hash, sizeof(rows.hash)) != 0;
	const bool full = over != Window.over || (stepped && !RowsDraw(window, rows)) || (over != 0 && (left != Window.left || right != Window.right))
	    || (Messaging && scroll != Window.scroll);
	const bool changes = full || left != Window.left || right != Window.right || scroll != Window.scroll;
	const bool cursorMoved = cursor.hash != Cursor.hash || cursor.bottom != Cursor.bottom;

	/* The cursor lies on top of everything: it is lifted off before anything is drawn, and laid down again after. */
	if (Cursor.hash != 0) {
		if (Cursor.bottom)
			CursorCopy(hud, Cursor.box, UI_HUD_H, true);
		else
			CursorCopy(window, Cursor.box, UI_WINDOW_H, true);
	}

	Rows = rows;
	if (full && AutomapActive) {
		/* The side panels are left out. */
		if (!BandsDraw(window, 0, UI_WIDTH, 0, UI_WINDOW_H, MapPageDraw)) {
			Clear(window, { 0, 0, UI_WIDTH, UI_WINDOW_H });
			MapPageDraw(WindowSurface());
		}
		Window.area = {};
		Window.area.add(0, 0, UI_WIDTH, UI_WINDOW_H);
	} else if (full) {
		Clear(window, Window.box);
		Window.area = {};
		DrawLeft(window, Window.area);
		DrawRight(window, Window.area);
		DrawOver(Window.area);
	} else if (changes) {
		if (left != Window.left || right != Window.right) {
			/* Each half is its own: the one that didn't change keeps its dots. */
			Area area;
			if (left != Window.left) {
				/* A panel covers all of its half. */
				if (!CharFlag && !QuestLogIsOpen)
					Clear(window, { 0, 0, SideWidth, UI_WINDOW_H });
				DrawLeft(window, area);
			} else if (left != 0) {
				area.add(0, 0, SideWidth, UI_WINDOW_H);
			}
			if (right != Window.right) {
				if (!invflag && !SpellbookFlag)
					Clear(window, { SideWidth, 0, SideWidth, UI_WINDOW_H });
				DrawRight(window, area);
			} else if (right != 0) {
				area.add(SideWidth, 0, SideWidth, UI_WINDOW_H);
			}
			Window.area = area;
		}
		if (scroll != Window.scroll && qtextflag)
			DrawScroll();
	}

	drawn |= HudDraw(hud, cursor, cursorMoved);
	if (const uint32_t tabs = TabsNow(); tabs != Tabs) {
		Tabs = tabs;
		drawn |= UI_TABS;
	}

	Area area = Window.area;
	if (cursor.hash != 0 && !cursor.bottom) {
		CursorCopy(window, cursor.box, UI_WINDOW_H, false);
		CursorDraw(cursor);
		area.add(cursor.box.x, cursor.box.y, cursor.box.w, cursor.box.h);
	}
	const bool windowChanged = changes || stepped || (cursorMoved && ((cursor.hash != 0 && !cursor.bottom) || (Cursor.hash != 0 && !Cursor.bottom)));
	if (windowChanged) {
		Window.box = area.box(UI_WINDOW_H);
		drawn |= UI_WINDOW;
	}
	Window.left = left;
	Window.right = right;
	Window.over = over;
	Window.scroll = scroll;
	ui_window_box = Window.box;


	Cursor = { cursor.hash, cursor.box, cursor.bottom };
	return drawn;
}
