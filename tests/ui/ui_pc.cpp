/**
 *    Name:         ui_pc.cpp
 *    Description:  The interface around the game that is played, on a PC: in place of logic/nopicture.cpp. A script opens what the pad
 *                  doesn't and takes pictures. By the environment: UI_BLOCK (UI.BIN), UI_DRAW (0: the script without drawing),
 *                  UI_SCRIPT (lines "tick command [number]"), UI_SHOTS (folder of the pictures), UI_PAL, UI_BAKE (see tools/packui.py).
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <string>
#include <unistd.h>
#include <vector>

#include <SDL3/SDL.h>

#include "control/control.hpp"
#include "controls/plrctrls.h"
#include "cursor.h"
#include "diablo.h"
#include "diablo_msg.hpp"
#include "inv.h"
#include "items.h"
#include "minitext.h"
#include "panels/charpanel.hpp"
#include "panels/quest_log.hpp"
#include "player.h"
#include "quests.h"
#include "stores.h"

#include "platform.h"
#include "ui.h"

using namespace devilution;

#include "chart_check.h"

namespace {

alignas(4) uint8_t WindowDots[UI_WIDTH * UI_WINDOW_H], BottomDots[UI_WIDTH * UI_HUD_H];
/* The screen's rows where game/view.c puts each plane. */
constexpr int ScreenRows = 448, TabsTop = 16, WindowTop = 40, HudTop = 380;
/* What the other side would have on its screen, copied only by what ui_draw() says changed. */
uint8_t WindowShown[UI_WIDTH * UI_WINDOW_H], BottomShown[UI_WIDTH * UI_HUD_H], TabsShown[UI_WIDTH * UI_TABS_H];
std::vector<uint8_t> Block;
uint8_t Palette[768];

struct Step {
	uint32_t tick;
	std::string command;
	long number;
};
std::vector<Step> Script;

uint32_t Ticks;
bool Started, Draw = true;
long HeapStart, HeapStartBytes, HeapDraw, HeapDrawMost;
uint32_t Calls, Changes;
double Spent, Worst;

std::vector<uint8_t> Read(const char *name)
{
	std::vector<uint8_t> bytes;
	FILE *file = name != nullptr ? fopen(name, "rb") : nullptr;
	if (file == nullptr)
		return bytes;
	uint8_t some[4096];
	for (size_t got; (got = fread(some, 1, sizeof(some), file)) > 0;)
		bytes.insert(bytes.end(), some, some + got);
	fclose(file);
	return bytes;
}

long Heap()
{
	return static_cast<long>(mallinfo2().uordblks);
}

void Bake(const char *name)
{
	static uint8_t dots[320 * 352];
	static SDL_Surface surface;
	surface.w = 320;
	surface.h = 352;
	surface.pitch = 320;
	surface.pixels = dots;
	ui_char_bake(Surface(&surface));
	FILE *file = fopen(name, "wb");
	fwrite(dots, 1, sizeof(dots), file);
	fclose(file);
	fflush(stdout);
	_exit(0);
}

void Start()
{
	if (Started)
		return;
	Started = true;
	if (const char *bake = getenv("UI_BAKE"))
		Bake(bake);
	Draw = getenv("UI_DRAW") == nullptr || getenv("UI_DRAW")[0] != '0';
	if (const char *script = getenv("UI_SCRIPT")) {
		FILE *file = fopen(script, "r");
		char line[128], command[32];
		while (file != nullptr && fgets(line, sizeof(line), file) != nullptr) {
			Step step { 0, "", 0 };
			if (sscanf(line, "%u %31s %ld", &step.tick, command, &step.number) >= 2) {
				step.command = command;
				Script.push_back(step);
			}
		}
		if (file != nullptr)
			fclose(file);
	}
	/* Without drawing too: the game measures item names with the panel's font. */
	Block = Read(getenv("UI_BLOCK"));
	if (Block.empty()) {
		fprintf(stderr, "no UI_BLOCK\n");
		_exit(1);
	}
	const std::vector<uint8_t> palette = Read(getenv("UI_PAL"));
	if (palette.size() == 768)
		memcpy(Palette, palette.data(), 768);
	const long before = Heap();
	ui_start(Block.data());
	HeapStart = Heap() - before;
}

void Shot(const char *name)
{
	const char *folder = getenv("UI_SHOTS");
	if (folder == nullptr || !Draw)
		return;
	const std::string path = std::string(folder) + "/" + name + ".ppm";
	FILE *file = fopen(path.c_str(), "wb");
	if (file == nullptr)
		return;
	fprintf(file, "P6\n640 %d\n255\n", ScreenRows);
	for (int y = 0; y < ScreenRows; y++) {
		for (int x = 0; x < 640; x++) {
			const auto over = [&](const uint8_t *plane, int top, int rows, uint8_t under) {
				const uint8_t one = y >= top && y < top + rows ? plane[(y - top) * 640 + x] : 0;
				return one != 0 ? one : under;
			};
			uint8_t dot = over(WindowShown, WindowTop, UI_WINDOW_H, 0);
			if (ui_tabs_shown())
				dot = over(TabsShown, TabsTop, UI_TABS_H, dot);
			dot = over(BottomShown, HudTop, UI_HUD_H, dot);
			const uint8_t grey[3] = { 96, 96, 96 };
			fwrite(dot != 0 ? &Palette[dot * 3] : grey, 1, 3, file);
		}
	}
	fclose(file);
}

/* Puts the pad's cursor over a slot of the inventory or the belt, as walking there with the d-pad does. */
void Hover(long slot)
{
	const Point origin = slot >= SLOTXY_BELT_FIRST ? GetMainPanel().position : GetRightPanel().position;
	MousePosition = InvRect[slot].position + Displacement { origin.x + 14, origin.y + 14 };
	/* logic/play.cpp never sets the hand that StartGame does. */
	if (pcurs == CURSOR_NONE)
		NewCursor(CURSOR_HAND);
	fprintf(stderr, "pcurs %d mouse %d,%d\n", pcurs, MousePosition.x, MousePosition.y);
}

void Run(const Step &step)
{
	Player &player = *MyPlayer;
	const std::string &command = step.command;
	const long n = step.number;
	if (command == "shot") {
		return;
	} else if (command == "inv") {
		invflag = true;
	} else if (command == "char") {
		CharFlag = true;
	} else if (command == "quests") {
		StartQuestlog();
	} else if (command == "quest") {
		Quests[n]._qactive = QUEST_ACTIVE;
		Quests[n]._qlog = true;
	} else if (command == "book") {
		SpellbookFlag = true;
	} else if (command == "close") {
		invflag = CharFlag = QuestLogIsOpen = SpellbookFlag = SpellSelectFlag = false;
		qtextflag = false;
		ActiveStore = TalkID::None;
		PauseMode = 0;
	} else if (command == "life") {
		player._pHitPoints = player._pMaxHP * static_cast<int>(n) / 100;
	} else if (command == "mana") {
		player._pMana = player._pMaxMana * static_cast<int>(n) / 100;
	} else if (command == "hover") {
		Hover(n);
	} else if (command == "points") {
		player._pStatPts = static_cast<int>(n);
	} else if (command == "spells") {
		player._pMemSpells = 0x1F;
		for (int i = 1; i <= 5; i++)
			player._pSplLvl[i] = 2;
		player._pRSpell = SpellID::Firebolt;
		player._pRSplType = SpellType::Spell;
	} else if (command == "spelllist") {
		SpellSelectFlag = true;
		MousePosition = { 12 + 56 * 10 + 20, 300 };
	} else if (command == "store") {
		StartStore(static_cast<TalkID>(n));
	} else if (command == "down") {
		StoreDown();
	} else if (command == "qtext") {
		InitQTextMsg(static_cast<_speech_id>(n));
	} else if (command == "msg") {
		InitDiabloMsg(static_cast<diablo_message>(n));
	} else if (command == "die") {
		MyPlayerIsDead = true;
	} else if (command == "alive") {
		MyPlayerIsDead = false;
	} else if (command == "chart") {
		ChartCheck(static_cast<unsigned>(n));
	} else if (command == "pause") {
		PauseMode = 2;
	} else if (command == "anew") {
		/* The window whole, for what was drawn a line at a time to be compared with. */
		memset(WindowDots, 0, sizeof(WindowDots));
		ui_window_lost();
	} else if (command == "wear") {
		for (Item &item : player.InvBody) {
			if (!item.isEmpty())
				item._iDurability = static_cast<int>(n);
		}
	} else if (command == "take") {
		/* The first item of the backpack in the hand. */
		if (player._pNumInv > 0) {
			player.HoldItem = player.InvList[0];
			player.RemoveInvItem(0);
			NewCursor(player.HoldItem);
		}
	} else {
		fprintf(stderr, "no command %s\n", command.c_str());
	}
}

void Frame()
{
	/* CreatePlayer frees the item sizes it loaded, and logic/play.cpp doesn't load them again as StartGame does: without them
	 * the inventory can't be opened. */
	if (Ticks == 0)
		InitCursor();
	for (const Step &step : Script) {
		if (step.tick == Ticks)
			Run(step);
	}
	if (Draw) {
		const long before = Heap();
		const auto from = std::chrono::steady_clock::now();
		const uint32_t drawn = ui_draw(WindowDots, BottomDots);
		const double us = std::chrono::duration<double, std::micro>(std::chrono::steady_clock::now() - from).count();
		HeapDraw += Heap() - before;
		HeapDrawMost = std::max(HeapDrawMost, HeapDraw);
		Calls++;
		Spent += us;
		Worst = std::max(Worst, us);
		if (drawn != 0)
			Changes++;
		const ui_box w = ui_window_box, b = ui_hud_box;
		if ((drawn & UI_WINDOW) != 0)
			memcpy(WindowShown, WindowDots, sizeof(WindowShown));
		if ((drawn & UI_TABS) != 0 && ui_tabs_shown())
		{
			/* Only the cells it names go to the picture, as on the console: what it wrote out of them is seen. */
			static uint8_t dots[640 * UI_TABS_H];
			memset(dots, 0xAA, sizeof(dots));
			ui_tabs_draw(dots);
			for (int i = 0; i < 640 * UI_TABS_H; i++) {
				const int cell = i % 640 / 8;
				if ((ui_tabs_cells[i / 640 / 8][cell >> 5] >> (cell & 31) & 1) != 0)
					TabsShown[i] = dots[i];
				else if (dots[i] != 0xAA)
					fprintf(stderr, "BOX WRONG in the sections' line at tick %u\n", Ticks);
			}
		}
		if ((drawn & UI_HUD) != 0) {
			for (int y = b.y; y < b.y + b.h; y++)
				memcpy(BottomShown + y * 640 + b.x, BottomDots + y * 640 + b.x, b.w);
		}
		/* The control of the box: what it left out is the same. */
		if (memcmp(BottomShown, BottomDots, sizeof(BottomShown)) != 0)
			fprintf(stderr, "BOX WRONG at tick %u\n", Ticks);
		if (drawn != 0 && getenv("UI_TRACE") != nullptr)
			fprintf(stderr, "tick %u drawn %u %.0f us window %d,%d %dx%d bottom %d,%d %dx%d\n", Ticks, drawn, us, w.x, w.y, w.w, w.h, b.x, b.y, b.w, b.h);
	}
	for (const Step &step : Script) {
		if (step.tick == Ticks && step.command == "shot")
			Shot(std::to_string(step.number).c_str());
	}
	Ticks++;
}

struct Report {
	~Report() { Say(); }
	static void Say()
	{
		if (Calls == 0)
			fprintf(stderr, "heap now %ld\n", Heap());
		if (Calls != 0)
			fprintf(stderr, "heap now %ld\n", Heap());
			fprintf(stderr, "ui: %u calls, %u drew, mean %.1f us, worst %.0f us; heap: start %ld, after the draws %ld, most %ld\n", Calls, Changes, Spent / Calls, Worst, HeapStart, HeapDraw, HeapDrawMost);
	}
};

} // namespace

/* ui_start() goes right after the tables are read and before the game is made; logic/ui-pc.sh wraps that call. */
extern "C" void __real_platform_tables_done(void);
extern "C" void __wrap_platform_tables_done(void)
{
	__real_platform_tables_done();
	Start();
}

void logic_kinds_ready(void) {}
void logic_level_ready(void) {}
void logic_scene_start(void) {}
void logic_wait(void)
{
	if (Ticks % 100 == 99)
		Report::Say();
	Frame();
}
void logic_scene_end(void) {}
void logic_level_leave(int) {}
