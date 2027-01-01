/**
 *    Name:         chart_check.h
 *    Description:  The map over the game (game/chart.c) beside the original's drawing of it, on a PC: ui_pc's command "chart N". The level
 *                  is seen a few big tiles at a time while the screen goes round it, N times; each time, what the plane has where the
 *                  screen is has to be, dot by dot, what DrawAutomapTile draws of all the big tiles at once. Says CHART WRONG if it isn't,
 *                  and how many different cells there were. The control: with one big tile's state kept from it, it must say so.
 *    Version:      0.1.0
 *    Created:      01-01-2027
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <random>
#include <set>

#include "automap.h"
#include "chart.h"
#include "levels/gendung.h"

namespace devilution {
extern void AutomapBlockDraw(const Surface &out, Point corner);
}

namespace {

constexpr int WholeWidth = 1408, WholeHeight = 768;
uint8_t ChartWhole[WholeWidth * WholeHeight];
uint32_t ChartCells[CHART_BYTES / 4], ChartNames[CHART_PAGES * 64 * 64];
bool ChartBlind;	/* the control */

Surface ChartSurface(SDL_Surface &surface, uint8_t *dots, int w, int h)
{
	surface = {};
	surface.w = surface.pitch = w;
	surface.h = h;
	surface.pixels = dots;
	return Surface(&surface, SDL_Rect { 0, 0, w, h });
}

void ChartBlock(uint8_t *dots, int32_t left, int32_t top)
{
	SDL_Surface surface;
	AutomapBlockDraw(ChartSurface(surface, dots, CHART_BLOCK, CHART_BLOCK), { left, top });
}

uint16_t ChartStateOf(uint32_t x, uint32_t y)
{
	return ChartBlind || AutomapView[x][y] == 0 ? 0 : static_cast<uint16_t>(AutomapView[x][y] << 8 | dungeon[x][y]);
}

/* The dots that are wrong on the screen at `left`, `top`. */
unsigned ChartWrong(int left, int top, const uint16_t *colours)
{
	SDL_Surface surface;
	std::memset(ChartWhole, 0, sizeof(ChartWhole));
	const Surface out = ChartSurface(surface, ChartWhole, WholeWidth, WholeHeight);
	/* One block as large as the chart is every big tile at its place: no reach has a part in it. */
	AutomapBlockDraw(out, { 0, 0 });
	unsigned wrong = 0;
	for (int y = top; y < top + 448; y++) {
		for (int x = left; x < left + 640; x++) {
			const int px = x & 1023, py = y & 511;
			const uint32_t name = ChartNames[(px / 512) * 4096 + (py / 8) * 64 + px % 512 / 8];
			const uint32_t dot = ChartCells[(name & 0x7FFF) * 8 + (py & 7)] >> ((7 - (px & 7)) * 4) & 15;
			const uint8_t want = x >= 0 && y >= 0 && x < WholeWidth && y < WholeHeight ? ChartWhole[y * WholeWidth + x] : 0;
			if ((dot == 0) != (want == 0) || (dot != 0 && colours[dot] != want))
				wrong++;
		}
	}
	return wrong;
}

/* The chart at the hero's place, as game/scene.cpp asks for it, beside the original's whole map: the dots that aren't at the same place. The
 * names at the top and the hero's arrow are only in the second. */
unsigned ChartPageWrong(Point tile)
{
	static uint8_t page[640 * 480];
	SDL_Surface surface;
	const Point view = ViewPosition, place = MyPlayer->position.tile;
	const int edge = leveltype == DTYPE_TOWN ? 8 : 16, middle = (gnScreenHeight - GetMainPanel().size.height) / 2;
	const int left = CHART_TILE_X(0, 0) + (tile.x - tile.y) * 8 - 320, top = CHART_TILE_Y(0, 0) + (tile.x + tile.y) * 4 - edge * 8 - 4 - middle;

	ViewPosition = MyPlayer->position.tile = tile;
	std::memset(page, 0, sizeof(page));
	DrawAutomap(ChartSurface(surface, page, 640, 480));
	ViewPosition = view;
	MyPlayer->position.tile = place;
	std::memset(ChartWhole, 0, sizeof(ChartWhole));
	AutomapBlockDraw(ChartSurface(surface, ChartWhole, WholeWidth, WholeHeight), { 0, 0 });
	unsigned wrong = 0;
	for (int y = 100; y < 340; y++) {
		for (int x = 0; x < 640; x++) {
			if (std::abs(x - 320) <= CHART_ARROW_WIDTH / 2 && std::abs(y - middle) <= CHART_ARROW_HEIGHT / 2)
				continue;
			const int cx = x + left, cy = y + top;
			wrong += page[y * 640 + x] != (cx >= 0 && cy >= 0 && cx < WholeWidth && cy < WholeHeight ? ChartWhole[cy * WholeWidth + cx] : 0);
		}
	}
	return wrong;
}

void ChartCheck(unsigned times)
{
	static constexpr chart_source_t Source = { ChartBlock, ChartStateOf };
	static uint8_t view[DMAXX][DMAXY];
	uint16_t same[256], colours[16] = {};
	uint8_t scratch[CHART_BLOCK * CHART_BLOCK] __attribute__((aligned(4)));

	std::memcpy(view, AutomapView, sizeof(view));
	for (int i = 0; i < 256; i++)
		same[i] = static_cast<uint16_t>(i);
	chart_colours_set(colours, same);
	for (const bool blind : { false, true }) {
		std::mt19937 random { 1 };
		unsigned wrong = 0, blocks = 0;
		ChartBlind = blind;
		std::memset(AutomapView, 0, sizeof(AutomapView));
		chart_init(ChartCells, 0, ChartNames, 0);
		chart_start(&Source);
		int x = 20, y = 20;
		for (unsigned i = 0; i < times; i++) {
			/* A walk of a few big tiles, and what is seen from there. */
			x = std::clamp<int>(x + static_cast<int>(random() % 7) - 3, 0, DMAXX - 1);
			y = std::clamp<int>(y + static_cast<int>(random() % 7) - 3, 0, DMAXY - 1);
			for (unsigned n = random() % 6; n != 0; n--)
				AutomapView[std::clamp<int>(x + static_cast<int>(random() % 7) - 3, 0, DMAXX - 1)][std::clamp<int>(y + static_cast<int>(random() % 7) - 3, 0, DMAXY - 1)] = 1 + random() % 4;
			/* At the end the whole level is seen. */
			if (i + 30 == times)
				std::memset(AutomapView, MAP_EXP_SELF, sizeof(AutomapView));
			const int left = CHART_TILE_X(x, y) - 320 + static_cast<int>(random() % 32), top = CHART_TILE_Y(x, y) - 208 + static_cast<int>(random() % 16);
			chart_place(left, top);
			/* Until every column of big tiles was looked at with nothing left to draw. */
			for (int idle = 0; idle < DMAXX; idle = chart_work(scratch) ? 0 : idle + 1)
				blocks++;
			wrong += ChartWrong(left, top, colours);
		}
		std::set<uint32_t> cells(ChartNames, ChartNames + CHART_PAGES * 4096);
		uint32_t last = 0;
		for (uint32_t i = 0; i < CHART_BYTES / 4; i++)
			if (i < 1400 * 8 && ChartCells[i] != 0)
				last = i / 8;
		if (blind)
			fprintf(stderr, "%s\n", wrong != 0 ? "chart: the control is seen" : "CHART WRONG: the control isn't seen");
		else
			fprintf(stderr, "%s: level %d, %u dots wrong, %u calls, %u cells kept, %zu in the plane\n", wrong != 0 ? "CHART WRONG" : "chart", currlevel, wrong, blocks, last + 1, cells.size());
	}
	unsigned wrong = 0;
	std::memset(AutomapView, MAP_EXP_SELF, sizeof(AutomapView));
	for (const Point tile : { Point { 50, 50 }, Point { 51, 50 }, Point { 50, 61 }, Point { 71, 45 } })
		wrong += ChartPageWrong(tile);
	fprintf(stderr, "%s: %u dots not at the original's place\n", wrong != 0 ? "CHART WRONG" : "chart", wrong);
	std::memcpy(AutomapView, view, sizeof(view));
}

} // namespace
