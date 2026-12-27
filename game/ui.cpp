/**
 *    Name:         ui.cpp
 *    Description:  DevilutionX's panels drawn on plain 8 bit surfaces that somebody else puts on the screen.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include "ui.h"

#include <algorithm>
#include <cstring>
#include <optional>

#include <SDL3/SDL.h>

#include "control/control.hpp"
#include "control/control_flasks.hpp"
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
#include "items.h"
#include "lighting.h"
#include "levels/trigs.h"
#include "minitext.h"
#include "monster.h"
#include "objects.h"
#include "panels/charpanel.hpp"
#include "panels/info_box.hpp"
#include "panels/quest_log.hpp"
#include "panels/spell_book.hpp"
#include "panels/spell_list.hpp"
#include "player.h"
#include "quests.h"
#include "stores.h"
#include "utils/clx_decode.hpp"

extern "C" {
ui_box ui_window_box;
ui_box ui_bottom_box;
uint32_t ui_bottom_cells[UI_BOTTOM_H / 8][3];
uint8_t ui_black, ui_dark;
}

namespace devilution {

namespace {

constexpr int ScreenHeight = 480;
constexpr int BottomTop = ScreenHeight - UI_BOTTOM_H;
constexpr int PanelTop = 352;
constexpr int SideWidth = 320;
constexpr int CellsAcross = UI_WIDTH / 8;
constexpr int CellsDown = UI_BOTTOM_H / 8;
constexpr int SmallIconWidth = 37;
constexpr int SmallIconHeight = 38;
constexpr int LargeIconSize = 56;
constexpr int BulbSize = 88;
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

/* Deflate without its wrapper, canonical codes read a bit at a time: small, and what it unpacks is a few KB. */
struct Bits {
	const uint8_t *in;
	uint32_t held;
	int count;
};

uint32_t Take(Bits &bits, int count)
{
	while (bits.count < count) {
		bits.held |= static_cast<uint32_t>(*bits.in++) << bits.count;
		bits.count += 8;
	}
	const uint32_t value = bits.held & ((1u << count) - 1);
	bits.held >>= count;
	bits.count -= count;
	return value;
}

struct Codes {
	uint16_t count[16];
	uint16_t symbol[288];
};

void CodesMake(Codes &codes, const uint8_t *lengths, int count)
{
	uint16_t at[16];
	std::memset(codes.count, 0, sizeof(codes.count));
	for (int i = 0; i < count; i++)
		codes.count[lengths[i]]++;
	codes.count[0] = 0;
	at[1] = 0;
	for (int i = 1; i < 15; i++)
		at[i + 1] = at[i] + codes.count[i];
	for (int i = 0; i < count; i++) {
		if (lengths[i] != 0)
			codes.symbol[at[lengths[i]]++] = i;
	}
}

int Decode(Bits &bits, const Codes &codes)
{
	int code = 0, first = 0, index = 0;
	for (int length = 1; length < 16; length++) {
		code |= Take(bits, 1);
		const int count = codes.count[length];
		if (code - first < count)
			return codes.symbol[index + code - first];
		index += count;
		first = (first + count) << 1;
		code <<= 1;
	}
	return 256;
}

/* Returns where the output ends. Matches may reach into what is before `out`. */
uint8_t *Inflate(const uint8_t *in, uint8_t *out)
{
	static const uint16_t LengthBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
	static const uint8_t LengthExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
	static const uint16_t DistanceBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
	static const uint8_t DistanceExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
	static const uint8_t Order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

	Bits bits { in, 0, 0 };
	Codes literals, distances;
	uint8_t lengths[320];
	bool last;
	do {
		last = Take(bits, 1) != 0;
		const uint32_t kind = Take(bits, 2);
		if (kind == 0) {
			bits.held = 0;
			bits.count = 0;
			uint32_t size = bits.in[0] | bits.in[1] << 8;
			bits.in += 4;
			std::memcpy(out, bits.in, size);
			out += size;
			bits.in += size;
			continue;
		}
		if (kind == 1) {
			for (int i = 0; i < 288; i++)
				lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
			CodesMake(literals, lengths, 288);
			std::memset(lengths, 5, 30);
			CodesMake(distances, lengths, 30);
		} else {
			const int literalCount = Take(bits, 5) + 257;
			const int distanceCount = Take(bits, 5) + 1;
			const int codeCount = Take(bits, 4) + 4;
			std::memset(lengths, 0, 19);
			for (int i = 0; i < codeCount; i++)
				lengths[Order[i]] = Take(bits, 3);
			CodesMake(literals, lengths, 19);
			for (int i = 0; i < literalCount + distanceCount;) {
				const int symbol = Decode(bits, literals);
				if (symbol < 16) {
					lengths[i++] = symbol;
					continue;
				}
				const uint8_t value = symbol == 16 ? lengths[i - 1] : 0;
				int repeat = symbol == 16 ? Take(bits, 2) + 3 : symbol == 17 ? Take(bits, 3) + 3 : Take(bits, 7) + 11;
				while (repeat-- > 0)
					lengths[i++] = value;
			}
			CodesMake(literals, lengths, literalCount);
			CodesMake(distances, lengths + literalCount, distanceCount);
		}
		for (;;) {
			const int symbol = Decode(bits, literals);
			if (symbol == 256)
				break;
			if (symbol < 256) {
				*out++ = symbol;
				continue;
			}
			int length = LengthBase[symbol - 257] + Take(bits, LengthExtra[symbol - 257]);
			const int code = Decode(bits, distances);
			const uint8_t *from = out - (DistanceBase[code] + Take(bits, DistanceExtra[code]));
			while (length-- > 0)
				*out++ = *from++;
		}
	} while (!last);
	return out;
}

/* LZ4's blocks into the scratch: what is unpacked at each redraw (a side panel's background, a flask's bulb), which is why it isn't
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
SDL_Surface WindowDots, BottomDots, PanelDots, BulbDots;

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

/* The screen's coordinates over the bottom's memory: nothing that is drawn there goes above its first row. */
Surface BottomSurface()
{
	return Surface(&BottomDots, SDL_Rect { 0, -BottomTop, UI_WIDTH, ScreenHeight });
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

/* The character panel's lambdas clamp the player's stat points as they are read, and the logic must not see that. */
template <typename F>
void KeepingStatPoints(F &&draw)
{
	const int points = InspectPlayer->_pStatPts;
	draw();
	InspectPlayer->_pStatPts = points;
}

uint32_t LeftSignature()
{
	Hash hash;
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
		add(7, LevelButtonDown);
	if (DurabilityShown()) {
		const Player &player = *MyPlayer;
		add(8, Durability(player.InvBody[INVLOC_HEAD]) | Durability(player.InvBody[INVLOC_CHEST]) << 4
		        | Durability(player.InvBody[INVLOC_HAND_LEFT]) << 8 | Durability(player.InvBody[INVLOC_HAND_RIGHT]) << 12
		        | (IsRightPanelOpen() ? 1u << 16 : 0));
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
	if (PauseMode != 0)
		add(14, 1);
	return any ? hash.value | 1 : 0;
}

void DrawLeft(uint8_t *dots, Area &area)
{
	const Surface out = WindowSurface();
	if (CharFlag) {
		UnpackSide("bg/char", dots);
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
	DrawString(out, "You have died", { { 0, 156 }, { UI_WIDTH, 0 } },
	    { .flags = UiFlags::FontSize42 | UiFlags::ColorGold | UiFlags::AlignCenter, .spacing = 2 });
	DrawString(out, "Press START to restart in town.", { { 0, 208 }, { UI_WIDTH, 0 } },
	    { .flags = UiFlags::FontSize30 | UiFlags::ColorGold | UiFlags::AlignCenter, .spacing = 2 });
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
		DrawDurIcon(out);
		if (IsRightPanelOpen())
			area.add(112, 296, 208, 40);
		else
			area.add(432, 296, 208, 40);
	}
	if (LevelButtonShown()) {
		DrawLevelButton(out);
		area.add(0, 288, 120, 64);
	}
	if (qtextflag) {
		DrawQText(out);
		area.add(24, 24, 592, 304);
	}
	if (SpellSelectFlag) {
		DrawSpellList(out);
		SpellListInfo = InfoString.str().empty() ? StringOrView {} : StringOrView { std::string(InfoString.str()) };
		for (const SpellListItem &item : GetSpellListItems())
			area.add(item.location.x, item.location.y - LargeIconSize, LargeIconSize, LargeIconSize + 1);
	}
	if (Messaging) {
		DrawDiabloMsg(out);
		area.add((UI_WIDTH - MessageWidth) / 2, (UI_WINDOW_H - MessageHeight) / 2, MessageWidth, MessageHeight);
	}
	if (MyPlayerIsDead) {
		DeathText(out);
		area.add(0, 144, UI_WIDTH, 112);
	} else if (PauseMode != 0) {
		DrawString(out, "Pause", { { 0, 148 }, { UI_WIDTH, 0 } },
		    { .flags = UiFlags::FontSize42 | UiFlags::ColorGold | UiFlags::AlignCenter, .spacing = 2 });
		area.add(0, 144, UI_WIDTH, 56);
	}
}

/* The quest text's lines alone, over the box's black: what a step of the scroll costs. */
void DrawScroll()
{
	const Surface out = WindowSurface();
	FillRect(out, 27, 49, 585, 260, ui_black);
	ui_qtext_content(out.subregionY(49, 260));
}

/* ---- the cursor ---- */

struct CursorWanted {
	uint32_t hash;
	Point position; /* The sprite's bottom left, on the screen. */
	ui_box box;
	bool bottom;
};

CursorWanted CursorNow()
{
	CursorWanted wanted {};
	if (pcurs <= CURSOR_NONE || qtextflag || IsPlayerInStore()
	    || !(invflag || pcurs == CURSOR_TELEPORT || (CharFlag && MyPlayer->_pStatPts > 0)))
		return wanted;
	const Size size = GetInvItemSize(pcurs);
	const Displacement offset = MyPlayer->HoldItem.isEmpty() ? Displacement { 0, 0 } : Displacement { size.width / 2, size.height / 2 };
	const Point corner = MousePosition - offset;
	wanted.bottom = MousePosition.y >= PanelTop;
	wanted.position = corner + Displacement { 0, size.height - 1 };
	wanted.box = { corner.x - 1, corner.y - 1 - (wanted.bottom ? BottomTop : 0), size.width + 2, size.height + 2 };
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
	const Surface out = wanted.bottom ? BottomSurface() : WindowSurface();
	const ClxSprite sprite = ui_item_sprite(pcurs);
	if (pcurs >= CURSOR_FIRSTITEM && !MyPlayer->HoldItem.isEmpty()) {
		ClxDrawOutline(out, GetOutlineColor(MyPlayer->HoldItem, true), wanted.position, sprite);
		DrawItem(MyPlayer->HoldItem, out, wanted.position, sprite);
	} else {
		ClxDraw(out, wanted.position, sprite);
	}
}

/* ---- the bottom ---- */

/* The parts of the bottom, in its own coordinates. */
constexpr ui_box LifeArea = { 96, 0, 88, 104 };
constexpr ui_box ManaArea = { 464, 0, 88, 104 };
constexpr ui_box BeltArea = { 205, 21, 232, 28 };
constexpr ui_box SpellArea = { 565, 80, 56, 56 };
constexpr ui_box InfoArea = { 177, 62, 288, 64 };

struct Parts {
	uint32_t life, mana, belt, spell, info, infoAfter;
	const uint8_t *panel;
} Bottom;

/* The rectangles drawn on in a call, one by one: the two globes at once are not a reason to look through the whole panel. */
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
	const int y0 = std::max(box.y, 0) / 8, y1 = (std::min(box.y + box.h, UI_BOTTOM_H) + 7) / 8;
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
				ui_bottom_cells[cy][cx >> 5] |= 1u << (cx & 31);
				changed.add(cx * 8, cy * 8, 8, 8);
			}
		}
	}
}

/* The panel's dots under a part, and nothing above the panel. */
void BottomRestore(uint8_t *dots, const uint8_t *panel, const ui_box &box)
{
	for (int y = box.y; y < box.y + box.h; y++) {
		uint8_t *row = dots + y * UI_WIDTH + box.x;
		if (y < UI_BOTTOM_H - (ScreenHeight - PanelTop))
			std::memset(row, 0, box.w);
		else
			std::memcpy(row, panel + y * UI_WIDTH + box.x, box.w);
	}
}

/* The percentages are the player's, and only the original's drawing sets them: put back what was there. */
void Flask(uint8_t *dots, bool life)
{
	const Surface out = BottomSurface();
	Player &player = *MyPlayer;
	BottomRestore(dots, Bottom.panel, life ? LifeArea : ManaArea);
	/* The empty bulb is unpacked into the scratch for as long as its flask is drawn. */
	static_assert(BulbSize * BulbSize <= ScratchSize);
	Unpack(life ? "bulbs/life" : "bulbs/mana", BulbSize, [](uint32_t) {});
	const auto percent = life ? player._pHPPer : player._pManaPer;
	if (life) {
		player.UpdateHitPointPercentage();
		DrawLifeFlaskLower(out, true);
		DrawLifeFlaskUpper(out);
		player._pHPPer = percent;
	} else {
		player.UpdateManaPercentage();
		DrawManaFlaskLower(out, true);
		DrawManaFlaskUpper(out);
		player._pManaPer = percent;
	}
}

uint32_t LifeSignature()
{
	const auto before = MyPlayer->_pHPPer;
	MyPlayer->UpdateHitPointPercentage();
	const uint32_t value = MyPlayer->_pHPPer;
	MyPlayer->_pHPPer = before;
	return value + 1;
}

uint32_t ManaSignature()
{
	const auto before = MyPlayer->_pManaPer;
	MyPlayer->UpdateManaPercentage();
	const uint32_t value = MyPlayer->_pManaPer;
	MyPlayer->_pManaPer = before;
	return value + 1;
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
	return hash.value;
}

uint32_t BottomDraw(uint8_t *dots, const uint8_t *panel, const CursorWanted &cursor, bool cursorMoved)
{
	Touched touched;
	const bool all = Bottom.panel != panel;
	Bottom.panel = panel;
	SurfaceSet(PanelDots, panel, UI_WIDTH, UI_BOTTOM_H);

	const uint32_t life = LifeSignature(), mana = ManaSignature(), belt = BeltSignature(), spell = SpellSignature();
	if (SpellSelectFlag)
		InfoString = SpellListInfo.str().empty() ? StringOrView {} : StringOrView { std::string_view(SpellListInfo.str()) };
	const uint32_t info = InfoSignature();
	const bool infoChanged = info != Bottom.info && info != Bottom.infoAfter;

	if (cursorMoved && Cursor.hash != 0 && Cursor.bottom)
		touched.add(Cursor.box);
	if (all) {
		constexpr ui_box Whole = { 0, 0, UI_WIDTH, UI_BOTTOM_H };
		BottomRestore(dots, panel, Whole);
		touched.add(Whole);
		std::memset(CellHash, 0, sizeof(CellHash));
	}

	const Surface out = BottomSurface();
	/* The info box's rectangle takes one column of the mana globe with it: that column is put back. */
	if (all || infoChanged) {
		uint8_t column[InfoArea.h];
		for (int y = 0; y < InfoArea.h; y++)
			column[y] = dots[(InfoArea.y + y) * UI_WIDTH + ManaArea.x];
		DrawInfoBox(out);
		for (int y = 0; y < InfoArea.h; y++)
			dots[(InfoArea.y + y) * UI_WIDTH + ManaArea.x] = column[y];
		Bottom.info = info;
		Bottom.infoAfter = InfoSignature();
		touched.add(InfoArea);
	}
	if (all || life != Bottom.life) {
		Flask(dots, true);
		touched.add(LifeArea);
	}
	if (all || mana != Bottom.mana) {
		Flask(dots, false);
		touched.add(ManaArea);
	}
	if (all || belt != Bottom.belt) {
		DrawInvBelt(out);
		touched.add(BeltArea);
	}
	if (all || spell != Bottom.spell) {
		BottomRestore(dots, panel, SpellArea);
		DrawSpell(out);
		touched.add(SpellArea);
	}
	Bottom.life = life;
	Bottom.mana = mana;
	Bottom.belt = belt;
	Bottom.spell = spell;

	if (cursor.hash != 0 && cursor.bottom) {
		CursorCopy(dots, cursor.box, UI_BOTTOM_H, false);
		CursorDraw(cursor);
		if (cursorMoved)
			touched.add(cursor.box);
	}

	Area changed;
	std::memset(ui_bottom_cells, 0, sizeof(ui_bottom_cells));
	for (int i = 0; i < touched.count; i++)
		CellsCheck(dots, touched.list[i], changed);
	ui_bottom_box = changed.box(UI_BOTTOM_H);
	return ui_bottom_box.w != 0 ? UI_BOTTOM : 0;
}

} // namespace

/* ---- what the copies of DevilutionX's files call ---- */

const uint8_t *ui_file(std::string_view path, size_t *size)
{
	return Find(path, size);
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
		Inflate(packed + 2, Scratch);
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
	Inflate(packed, Scratch + width * height);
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
	static const Rectangle Rect { { 0, 0 }, { UI_WIDTH, ScreenHeight } };
	return Rect;
}

} // namespace devilution

using namespace devilution;

extern "C" void ui_start(const uint8_t *assets)
{
	Block = assets;
	const uint8_t *black = Find("black", nullptr);
	ui_black = black != nullptr ? black[0] : 0;
	ui_dark = black != nullptr ? black[1] : 0;

	SurfaceSet(BottomDots, nullptr, UI_WIDTH, UI_BOTTOM_H);
	SurfaceSet(PanelDots, ui_panel(), UI_WIDTH, UI_BOTTOM_H);
	BottomBuffer.emplace(SDLSurfaceUniquePtr { &PanelDots });
	SurfaceSet(BulbDots, Scratch, BulbSize, BulbSize);
	pLifeBuff.emplace(SDLSurfaceUniquePtr { &BulbDots });
	pManaBuff.emplace(SDLSurfaceUniquePtr { &BulbDots });

	/* All of these are read where they are (engine/load_clx.cpp). */
	pChrButtons = LoadClx("data\\charbut.clx");
	pQLogCel = LoadClx("data\\dot.clx");
	ui_char_background();
	ui_dur_icons_load();
	LoadSmallSelectionSpinner();
	InitInfoBoxGfx();
	InitQuestText();
	(void)InitSpellBook();
	if (const uint8_t *infra = Find("plrgfx/infra.trn", nullptr))
		std::memcpy(InfravisionTable.data(), infra, InfravisionTable.size());
}

extern "C" const uint8_t *ui_panel(void)
{
	return Find("panel", nullptr);
}

/* The window's dots are all 0 again, whatever was open: it is drawn anew. */
extern "C" void ui_window_lost(void)
{
	Window = {};
	if (!Cursor.bottom)
		Cursor = {};
}

extern "C" uint32_t ui_draw(uint8_t *window, uint8_t *bottom, const uint8_t *panel)
{
	uint32_t drawn = 0;
	SurfaceSet(WindowDots, window, UI_WIDTH, UI_WINDOW_H);
	SurfaceSet(BottomDots, bottom, UI_WIDTH, UI_BOTTOM_H);

	const CursorWanted cursor = CursorNow();
	const uint32_t left = LeftSignature(), right = RightSignature(), over = OverSignature();
	const uint32_t scroll = qtextflag ? static_cast<uint32_t>(ui_qtext_scroll()) : 0;

	/* A message over a scrolling text is drawn over it again. */
	const bool full = over != Window.over || (over != 0 && (left != Window.left || right != Window.right))
	    || (Messaging && scroll != Window.scroll);
	const bool changes = full || left != Window.left || right != Window.right || scroll != Window.scroll;
	const bool cursorMoved = cursor.hash != Cursor.hash || cursor.bottom != Cursor.bottom;

	/* The cursor lies on top of everything: it is lifted off before anything is drawn, and laid down again after. */
	if (Cursor.hash != 0) {
		if (Cursor.bottom)
			CursorCopy(bottom, Cursor.box, UI_BOTTOM_H, true);
		else
			CursorCopy(window, Cursor.box, UI_WINDOW_H, true);
	}

	if (full) {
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

	const uint32_t bottomDrawn = BottomDraw(bottom, panel, cursor, cursorMoved);

	Area area = Window.area;
	if (cursor.hash != 0 && !cursor.bottom) {
		CursorCopy(window, cursor.box, UI_WINDOW_H, false);
		CursorDraw(cursor);
		area.add(cursor.box.x, cursor.box.y, cursor.box.w, cursor.box.h);
	}
	const bool windowChanged = changes || (cursorMoved && ((cursor.hash != 0 && !cursor.bottom) || (Cursor.hash != 0 && !Cursor.bottom)));
	if (windowChanged) {
		Window.box = area.box(UI_WINDOW_H);
		drawn |= UI_WINDOW;
	}
	Window.left = left;
	Window.right = right;
	Window.over = over;
	Window.scroll = scroll;
	ui_window_box = Window.box;
	drawn |= bottomDrawn;

	Cursor = { cursor.hash, cursor.box, cursor.bottom };
	return drawn;
}
