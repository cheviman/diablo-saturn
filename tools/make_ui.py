# Name:         make_ui.py
# Description:  DevilutionX's files as the interface needs them, in patched-play/: py tools/make_ui.py, from the project's folder. Every
#               change is under DIABLO_UI, so a build without the interface gets the files as they were. upstream/ stays as it is;
#               the difference is also left in patches/ui.patch.
# Version:      0.2.0
# Created:      26-12-2026
# Modified:     01-01-2027 (0.2.0: the map a block at a time for the plane over the game, game/chart.h)
# Author:       Sebastian Toyos
import os
import re

from patching import SOURCE, files_write, once, text_get

def guarded(new, old):
	return "#ifdef DIABLO_UI\n" + new + "#else\n" + old + "#endif\n"

def change(text, old, new):
	return once(text, old, guarded(new, old))

def include(text, after):
	return once(text, after, after + '#ifdef DIABLO_UI\n#include "ui.h"\n#endif\n')

def before_end(text, code):
	end = "} // namespace devilution"
	at = text.rindex(end)
	return text[:at] + "#ifdef DIABLO_UI\n" + code + "#endif\n\n" + text[at:]

files = []

def put(name, text):
	# A copy is in another folder: what the original finds beside itself is named from Source/.
	folder = os.path.dirname(name)
	if folder:
		text = re.sub(r'#include "([^"/]+)"', lambda m: '#include "%s/%s"' % (folder, m[1]) if os.path.exists(SOURCE + folder + "/" + m[1]) else m[0], text)
	files.append((name, text))

# The files that stay in UI.BIN are read where they are: nothing frees them.
text = include(text_get(SOURCE + "engine/load_clx.cpp"), '#include "engine/load_file.hpp"\n')
in_place = """	size_t inPlace;
	if (const uint8_t *found = ui_file(path, &inPlace))
		return OwnedClxSpriteListOrSheet::FromBuffer(std::unique_ptr<uint8_t[]>(const_cast<uint8_t *>(found)), inPlace);
"""
for head in ("OptionalOwnedClxSpriteListOrSheet LoadOptionalClxListOrSheet(const char *path)\n{\n",
		"std::expected<OwnedClxSpriteListOrSheet, std::string> LoadClxListOrSheetWithStatus(const char *path)\n{\n"):
	text = once(text, head, head + "#ifdef DIABLO_UI\n" + in_place + "#endif\n")
put("engine/load_clx.cpp", text)

text = include(text_get(SOURCE + "engine/render/text_render.cpp"), '#include "engine/load_file.hpp"\n')
text = change(text, "		LoadFileInMem(ColorTranslations[color], *ColorTranslationsData[color]);\n", """		size_t size;
		if (const uint8_t *found = ui_file(ColorTranslations[color], &size))
			memcpy(ColorTranslationsData[color]->data(), found, size);
		else
			LoadFileInMem(ColorTranslations[color], *ColorTranslationsData[color]);
""")
text = change(text, "void UnloadFonts()\n{\n	Fonts.clear();\n}\n", "void UnloadFonts()\n{\n	/* The fonts are UI.BIN's: freeing them would free that. */\n}\n")
# An outline of 0 would be a clear one: the planes' 0 is what is behind.
text = change(text, "		ClxDrawOutlineSkipColorZero(out, 0, { position.x, position.y + glyph.height() - 1 }, glyph);\n", "		ClxDrawOutlineSkipColorZero(out, ui_black, { position.x, position.y + glyph.height() - 1 }, glyph);\n")
put("engine/render/text_render.cpp", text)

# The icons are kept compressed, as dots: ui.cpp draws them.
text = include(text_get(SOURCE + "panels/spell_icons.cpp"), '#include "engine/render/clx_render.hpp"\n')
for head, body in (("std::expected<void, std::string> LoadLargeSpellIcons()\n{\n", "	SetSpellTrans(SpellType::Skill);\n	return {};\n"),
		("std::expected<void, std::string> LoadSmallSpellIcons()\n{\n", "	return {};\n"),
		("void DrawLargeSpellIcon(const Surface &out, Point position, SpellID spell)\n{\n", "	ui_icon_draw(out, position, GetSpellIconFrame(spell), true, SplTransTbl);\n"),
		("void DrawSmallSpellIcon(const Surface &out, Point position, SpellID spell)\n{\n", "	ui_icon_draw(out, position, GetSpellIconFrame(spell), false, SplTransTbl);\n"),
		("void DrawLargeSpellIconBorder(const Surface &out, Point position, uint8_t color)\n{\n", "	UnsafeDrawBorder2px(out, Rectangle { Point { position.x, position.y - 55 }, Size { 56, 56 } }, color);\n"),
		("void DrawSmallSpellIconBorder(const Surface &out, Point position)\n{\n", "	UnsafeDrawBorder2px(out, Rectangle { Point { position.x, position.y - 37 }, Size { 37, 38 } }, SplTransTbl[PAL8_YELLOW + 2]);\n")):
	start = text.index(head) + len(head)
	stop = text.index("\n}\n", start) + 1
	text = text[:start] + guarded(body, text[start:stop]) + text[stop:]
put("panels/spell_icons.cpp", text)

# The item pictures come from UI.BIN (the logic's own are sizes without dots), and there is no table to blend with.
text = include(text_get(SOURCE + "inv.cpp"), '#include "engine/render/clx_render.hpp"\n')
old = "	ClxDraw(out, GetPanelPosition(UiPanels::Inventory, { 0, 351 }), (*pInvCels)[0]);\n"
text = change(text, old, "	/* ui.cpp has put the background there. */\n")
# The background's 254 is ui_dark there: the slot's colour is still 254's.
text = change(text, "			if (pix >= PAL16_GRAY) {\n				pix -= colorShift;\n", """			if (pix == ui_dark)
				pix = 254;
			if (pix >= PAL16_GRAY) {
				pix -= colorShift;
""")
start = text.index("void DrawInv(const Surface &out)\n{")
stop = text.index("\n}\n", text.index("void DrawInvBelt(const Surface &out)\n{")) + 3
part = text[start:stop]
line = "const ClxSprite sprite = GetInvItemSprite(cursId);\n"
count = part.count(line)
assert count == 3, count
for indent in ("\t\t\tXX", ):
	pass
lines = part.split("\n")
for i, one in enumerate(lines):
	if one.strip() == line.strip():
		lines[i] = guarded(one.replace("GetInvItemSprite", "ui_item_sprite") + "\n", one + "\n")[:-1]
part = "\n".join(lines)
part = change(part, "					ClxDrawBlended(out, { dstX, dstY }, sprite);\n", "					ui_draw_checker(out, { dstX, dstY }, sprite);\n")
text = text[:start] + part + text[stop:]
put("inv.cpp", text)

# The info box's lines about an item, which a game without a screen skips.
text = text_get(SOURCE + "items.cpp")
for head in ("void PrintItemDetails(const Item &item)\n{\n", "void PrintItemDur(const Item &item)\n{\n"):
	text = once(text, head + "	if (HeadlessMode)\n		return;\n", head + "#ifndef DIABLO_UI\n	if (HeadlessMode)\n		return;\n#endif\n")
put("items.cpp", text)

# The quest text's drawing doesn't close it: the game does, when ui_qtext_done() says so.
text = include(text_get(SOURCE + "minitext.cpp"), '#include "engine/render/text_render.hpp"\n')
text = change(text, "	if (y >= textHeight)\n		qtextflag = false;\n", "")
text = before_end(text, """uint32_t ui_qtext_id()
{
	return ScrollStart;
}

int ui_qtext_scroll()
{
	return std::min<int>(CalculateTextPosition(), static_cast<int>(LineHeight * TextLines.size()));
}

void ui_qtext_content(const Surface &out)
{
	DrawQTextContent(out);
}

extern "C" bool ui_qtext_done(void)
{
	return qtextflag && CalculateTextPosition() >= static_cast<int>(LineHeight * TextLines.size());
}
""")
put("minitext.cpp", text)

# A message goes when its time does, whether or not it is drawn again.
text = include(text_get(SOURCE + "diablo_msg.cpp"), '#include "engine/render/text_render.hpp"\n')
text = before_end(text, """const char *ui_msg_poll(int *width, int *height)
{
	if (!DiabloMessages.empty() && SDL_GetTicks() - msgStartTime >= DiabloMessages.front().duration) {
		DiabloMessages.pop_front();
		InitDiabloMsg();
	}
	if (DiabloMessages.empty())
		return nullptr;
	*width = LineWidth + 11;
	*height = OuterHeight;
	return DiabloMessages.front().text.c_str();
}
""")
put("diablo_msg.cpp", text)

# The character panel's background is made on the PC by tools/packui.py, with the original's own code.
text = include(text_get(SOURCE + "panels/charpanel.cpp"), '#include "engine/render/text_render.hpp"\n')
text = once(text, "UiFlags::ColorWhite, InspectPlayer->_pName }", "UiFlags::ColorWhite, std::string(_(InspectPlayer->_pName)) }")
start = text.index("std::expected<void, std::string> LoadCharPanel()\n{\n")
body = text[text.index("{\n", start) + 2:text.index("\n}\n", start) + 1]
body = once(body, "	const OwnedSurface out((*background)[0].width(), (*background)[0].height());\n", "")
body = once(body, "	Panel = SurfaceToClx(out);\n	return {};\n", "")
# The boxes are painted, and their words are written over them in the language of now.
body = once(body, "			DrawShadowString(out, entry);\n", "")
places = body[body.index("		const bool isSmallFontTall"):body.index("		for (auto &entry : panelEntries)")]
body = once(body, places, "")
body = body.replace("ASSIGN_OR_RETURN(OptionalOwnedClxSpriteList background, LoadClxWithStatus(\"data\\\\charbg.clx\"));", "OptionalOwnedClxSpriteList background = LoadClx(\"data\\\\charbg.clx\");")
for name in ("boxLeft", "boxMiddle", "boxRight"):
	end = {"boxLeft": "boxleftend", "boxMiddle": "boxmiddle", "boxRight": "boxrightend"}[name]
	body = once(body, "ASSIGN_OR_RETURN(OwnedClxSpriteList %s, LoadClxWithStatus(\"data\\\\%s.clx\"));" % (name, end), "OwnedClxSpriteList %s = LoadClx(\"data\\\\%s.clx\");" % (name, end))
text = before_end(text, """void ui_char_bake(const Surface &out)
{
""" + body + """}

void ui_char_background()
{
	Panel = LoadClx("data\\\\dot.clx");
""" + places.replace("\n\t\t", "\n\t").replace("\t\t", "\t", 1) + """}

void ui_char_words(const Surface &out)
{
	for (const auto &entry : panelEntries)
		DrawShadowString(out, entry);
}

uint32_t ui_char_signature()
{
	uint32_t hash = 2166136261u;
	const auto add = [&hash](uint32_t value) { hash = (hash ^ value) * 16777619u; };
	for (auto &entry : panelEntries) {
		if (entry.statDisplayFunc) {
			const StyledText text = (*entry.statDisplayFunc)();
			add(static_cast<uint32_t>(text.style));
			for (const char c : text.text)
				add(static_cast<uint8_t>(c));
		}
	}
	return hash;
}
""")
put("panels/charpanel.cpp", text)

text = include(text_get(SOURCE + "control/control_panel.cpp"), '#include "engine/render/clx_render.hpp"\n')
text = once(text, '#include "ui.h"\n', '#include "ui.h"\n#include "engine/load_clx.hpp"\n')
text = before_end(text, """void ui_dur_icons_load()
{
	pDurIcons = LoadClx("items\\\\duricons.clx");
}

bool ui_level_button()
{
	return IsLevelUpButtonVisible();
}
""")
put("control/control_panel.cpp", text)

# What the interface asks of two files that keep it to themselves.
text = include(text_get(SOURCE + "panels/quest_log.cpp"), '#include "panels/quest_log.hpp"\n')
text = before_end(text, "int ui_quest_selected()\n{\n	return SelectedQuest;\n}\n")
put("panels/quest_log.cpp", text)

text = include(text_get(SOURCE + "stores.cpp"), '#include "stores.h"\n')
text = before_end(text, "bool ui_store_full()\n{\n	return IsTextFullSize;\n}\n")
put("stores.cpp", text)

# The map a band of the window at a time (game/ui.cpp's BandsDraw), and only the tiles that reach it.
text = include(text_get(SOURCE + "automap.cpp"), '#include "automap.h"\n')
text = change(text, "			(gnScreenHeight - GetMainPanel().size.height) / 2\n", "			(gnScreenHeight - GetMainPanel().size.height) / 2 - ui_window_top()\n")
text = change(text, "	Point linePosition { 8, 8 };\n", "	Point linePosition { 24, 16 - ui_window_top() };	/* a television hides the edges */\n")
head = "void DrawAutomapTile(const Surface &out, Point center, Point map)\n{\n"
text = once(text, head, head + "#ifdef DIABLO_UI\n	constexpr int Reach = 48;	/* a tile's farthest dot, at the scale of 50 */\n	if (center.y < -Reach || center.y >= out.h() + Reach)\n		return;\n#endif\n")
# A dot of the map was two divisions by 100, and a page of the town's took 0.45 s. The scale and the kind of map don't change here.
text = once(text, "\nnamespace devilution {\n", """
namespace devilution {

#ifdef DIABLO_UI
namespace {

constexpr int MapScale = 50;

constexpr Displacement MapOffset(AmWidthOffset x, AmHeightOffset y)
{
	return { MapScale * static_cast<int>(x) / 100, MapScale * static_cast<int>(y) / 100 };
}

constexpr int MapLine(AmLineLength l)
{
	return MapScale * static_cast<int>(l) / 100;
}

inline void MapDot(const Surface &out, Point position, uint8_t color)
{
	out.SetPixel(position, color);
}

} // namespace
#define AmOffset MapOffset
#define AmLine MapLine
#define SetMapPixel MapDot
#endif
""")
head = "void DrawAutomapText(const Surface &out)\n{\n"
text = once(text, head, head + "#ifdef DIABLO_UI\n	if (ui_window_top() >= 64)	/* its lines end above */\n		return;\n#endif\n")
# The hero's arrow by itself: the console has it as a sprite.
head = "void DrawAutomapPlr(const Surface &out, const Displacement &myPlayerOffset, const Player &player)\n{\n"
at = text.index(head)
before = text.rindex("/**", 0, at)	# its comment goes with it
turn = text.index("	switch (player._pdir) {\n", at)
end = text.index("\n}\n", turn) + 1
arrow = text[turn:end].replace("player._pdir", "direction")
text = (text[:before] + "#ifdef DIABLO_UI\nvoid ArrowDraw(const Surface &out, Point base, Direction direction, uint8_t playerColor)\n{\n" + arrow + "}\n#endif\n\n" +
	text[before:turn] + "#ifdef DIABLO_UI\n	ArrowDraw(out, base, player._pdir, playerColor);\n#else\n" + text[turn:end] + "#endif\n" + text[end:])
# And the map a block at a time, for a plane that the game goes on under. A big tile's lines end within Reach of its middle
# (tests/ui/chart_check.h).
text = before_end(text, """void AutomapBlockDraw(const Surface &out, Point corner)
{
	constexpr int ReachX = 24, ReachY = 24;
	const int first = (corner.x - ReachX - CHART_TILE_X(0, 0)) >> 4, last = (corner.x + out.w() + ReachX - CHART_TILE_X(0, 0)) >> 4;
	const int bottom = (corner.y + out.h() + ReachY - CHART_TILE_Y(0, 0)) >> 3;

	for (int down = (corner.y - ReachY - CHART_TILE_Y(0, 0)) >> 3; down <= bottom; down++) {
		for (int across = first + ((first ^ down) & 1); across <= last; across += 2) {
			const Point map { (down + across) / 2, (down - across) / 2 };
			/* The dirt at the edges is drawn by the row out of the map. */
			if (map.x >= -1 && map.x < DMAXX && map.y >= -1 && map.y < DMAXY)
				DrawAutomapTile(out, { (across << 4) + CHART_TILE_X(0, 0) - corner.x, (down << 3) + CHART_TILE_Y(0, 0) - corner.y }, map);
		}
	}
}

void AutomapArrowDraw(const Surface &out, Direction direction)
{
	ArrowDraw(out, { out.w() / 2, out.h() / 2 }, direction, GetPlayerMapColor(MyPlayer->getId()));
}
""")
text = text.replace('#include "ui.h"\n', '#include "chart.h"\n#include "ui.h"\n', 1)
put("automap.cpp", text)

files_write("patched-play", "ui.patch", files)
