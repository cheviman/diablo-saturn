# Name:         make_play.py
# Description:  DevilutionX's files as the game that is played needs them, in patched-play/: py tools/make_play.py, from the project's
#               folder. No picture is loaded from the game's own formats, the levels left behind are kept in memory, and the pad is asked
#               without names. upstream/ stays as it is; the difference is also left in patches/play.patch.
# Version:      0.1.0
# Created:      26-12-2026
# Author:       Sebastian Toyos
from patching import SOURCE, files_write, once, text_get

# The level's pictures are game/scene.cpp's; of the game's own files the logic reads only which pieces each tile has.
diablo = text_get(SOURCE + "diablo.cpp")
diablo = once(diablo, """	assert(pDungeonCels == nullptr);
	constexpr int SpecialCelWidth = 64;
""", """	if (HeadlessMode) {
		const char *path = "levels\\\\l1data\\\\l1.til";
		switch (leveltype) {
		case DTYPE_TOWN: path = "levels\\\\towndata\\\\town.til"; break;
		case DTYPE_CATACOMBS: path = "levels\\\\l2data\\\\l2.til"; break;
		case DTYPE_CAVES: path = "levels\\\\l3data\\\\l3.til"; break;
		case DTYPE_HELL: path = "levels\\\\l4data\\\\l4.til"; break;
		default: break;
		}
		ASSIGN_OR_RETURN(pMegaTiles, LoadFileInMemWithStatus<MegaTile>(path));
		return {};
	}
	assert(pDungeonCels == nullptr);
	constexpr int SpecialCelWidth = 64;
""")
diablo = once(diablo, "	RETURN_IF_ERROR(LoadTrns());\n", "	if (!HeadlessMode)\n		RETURN_IF_ERROR(LoadTrns());\n")
# Nor its table, 44 KB of low work RAM: with nobody to call this, the linker leaves both out.
diablo = once(diablo, "	SetDungeonMicros(pDungeonCels, MicroTileLen);\n", "")
diablo = once(diablo, """	if (leveltype != DTYPE_TOWN) {
		RETURN_IF_ERROR(GetLevelMTypes());
		InitThemes();
""", """	if (leveltype != DTYPE_TOWN) {
		RETURN_IF_ERROR(GetLevelMTypes());
		logic_kinds_ready();
		InitThemes();
""")
diablo = once(diablo, """	RETURN_IF_ERROR(LoadSetMap());
	IncProgress();
	RETURN_IF_ERROR(GetLevelMTypes());
""", """	RETURN_IF_ERROR(LoadSetMap());
	IncProgress();
	RETURN_IF_ERROR(GetLevelMTypes());
	logic_kinds_ready();
""")
diablo = once(diablo, "\nnamespace devilution {\n", "\n#include \"platform.h\"\n\nnamespace devilution {\n")

# A towner's picture is found by what it is.
towners = text_get(SOURCE + "towners.cpp")
towners = once(towners, "	towner.ownedAnim = std::nullopt;\n	towner.ownedAnim = LoadCel(path, towner._tAnimWidth);\n	NewTownerAnim(towner, *towner.ownedAnim, frames, delay);\n",
	"	towner.ownedAnim = std::nullopt;\n	towner.anim = std::nullopt;\n	towner._tAnimLen = frames;\n	towner._tAnimFrame = 0;\n	towner._tAnimCnt = 0;\n	towner._tAnimDelay = delay;\n")
towners = once(towners, "	NewTownerAnim(towner, (*CowSprites)[static_cast<size_t>(entry.direction)], 12, 3);\n", "	LoadTownerAnimations(towner, nullptr, 12, 3);\n")
towners = once(towners, "	CowSprites.emplace(LoadCelSheet(\"towners\\\\animals\\\\cow\", 128));\n", "")

# Their names were translated as the town is made, and the language can change in the pause: now they are where they are read.
towners = once(towners, "	towner.name = _(entry.name.c_str());\n	towner.shortName = entry.shortName.empty() ? towner.name : _(entry.shortName.c_str());\n",
	"	towner.name = entry.name;\n	towner.shortName = entry.shortName.empty() ? entry.name : entry.shortName;\n")
towners = once(towners, "		towner.name = _(\"Slain Townsman\");\n", "		towner.name = N_(\"Slain Townsman\");\n")
towners = once(towners, "		return towner->name;\n", "		return _(towner->name.data());\n")
infobox = once(text_get(SOURCE + "control/control_infobox.cpp"), "InfoString = std::string_view(Towners[pcursmonst].name);", "InfoString = _(Towners[pcursmonst].name.data());")
# The copy is in another folder.
# The HUD's words are over the game: no panel's picture behind them, a black edge, and the lines closer in the 56 rows there are.
infobox = once(infobox, "	const int space[] = { 18, 12, 6, 3, 0 };\n	Rectangle infoBox = InfoBoxRect;\n\n	SetPanelObjectPosition(UiPanels::Main, infoBox);\n", """#ifdef DIABLO_UI
	const int space[] = { 0, 4, 2, 1, 0 };
	const int lines = 1 + static_cast<int>(c_count(InfoString.str(), '\\n'));
	Rectangle infoBox = ui_info_box(lines * (12 + space[std::min(4, lines - 1)]));
#else
	const int space[] = { 18, 12, 6, 3, 0 };
	Rectangle infoBox = InfoBoxRect;

	SetPanelObjectPosition(UiPanels::Main, infoBox);
#endif
""")
infobox = once(infobox, "	        .flags = InfoColor | UiFlags::AlignCenter | UiFlags::VerticalCenter | UiFlags::KerningFitSpacing,\n	        .spacing = 2,\n	        .lineHeight = lineHeight,\n", """#ifdef DIABLO_UI
	        .flags = InfoColor | UiFlags::Outlined | UiFlags::AlignCenter | UiFlags::VerticalCenter | UiFlags::KerningFitSpacing,
#else
	        .flags = InfoColor | UiFlags::AlignCenter | UiFlags::VerticalCenter | UiFlags::KerningFitSpacing,
#endif
	        .spacing = 2,
	        .lineHeight = lineHeight,
""")
panel_box = "	DrawPanelBox(out, MakeSdlRect(InfoBoxRect.position.x, InfoBoxRect.position.y + PanelPaddingHeight, InfoBoxRect.size.width, InfoBoxRect.size.height), GetMainPanel().position + Displacement { InfoBoxRect.position.x, InfoBoxRect.position.y });\n"
infobox = once(infobox, panel_box, "#ifndef DIABLO_UI\n" + panel_box + "#endif\n")
infobox = once(infobox, '#include "control.hpp"\n#include "control_panel.hpp"\n', '#include "control/control.hpp"\n#include "control/control_panel.hpp"\n#ifdef DIABLO_UI\n#include "ui.h"\n#endif\n')

# A level's bytes go to platform.h's store as they are, and are made and read where the next level's pictures will be: 160 KB that the
# heap doesn't have. Nobody else reads them, so they aren't enciphered.
save = text_get(SOURCE + "loadsave.cpp")
# The town's next seed is from the game's own, not from a clock: a PC given the same pad then finds the same town.
save = once(save, "		DungeonSeeds[0] = GenerateSeed();\n", "		DungeonSeeds[0] = SeedNext();\n")
save = once(save, """class LoadHelper {
	std::unique_ptr<std::byte[]> m_buffer_;
	size_t m_cur_ = 0;
	size_t m_size_;
""", """class LoadHelper {
	const std::byte *m_buffer_;
	size_t m_cur_ = 0;
	size_t m_size_ = 0;
""")
save = once(save, """		if (archive)
			m_buffer_ = ReadArchive(*archive, szFileName, &m_size_);
		else
			m_buffer_ = nullptr;
""", """		m_buffer_ = reinterpret_cast<const std::byte *>(StoreRead(szFileName, &m_size_));
""")
save = once(save, "	std::unique_ptr<std::byte[]> m_buffer_;\n	size_t m_cur_ = 0;\n	size_t m_capacity_;\n", "	std::byte *m_buffer_;\n	size_t m_cur_ = 0;\n	size_t m_capacity_;\n")
save = once(save, "	    , m_buffer_(new std::byte[codec_get_encoded_len(bufferLen)])\n", "	    , m_buffer_(reinterpret_cast<std::byte *>(platform_scratch(bufferLen)))\n")
save = once(save, """		const auto encodedLen = codec_get_encoded_len(m_cur_);
		const char *const password = pfile_get_password();
		codec_encode(m_buffer_.get(), m_cur_, encodedLen, password);
		m_mpqWriter.WriteFile(m_szFileName_, m_buffer_.get(), encodedLen);
""", """		StoreWrite(m_szFileName_, reinterpret_cast<const uint8_t *>(m_buffer_), m_cur_);
""")
save = once(save, "\nnamespace devilution {\n", "\n#include \"platform.h\"\n#include \"store.h\"\n\nnamespace devilution {\n")

# The pad: which monster is near, in a window as wide as the light and with no list; and the buttons by what they are.
pad = text_get(SOURCE + "controls/plrctrls.cpp")
first = pad.index("void FindRangedTarget()\n{")
last = pad.index("void CheckMonstersNearby()")
pad = pad[:first] + text_get("logic/fast/melee_target.inc") + "\n" + pad[last:]
pad = once(pad, """		const ControllerButtonCombo standGroundCombo = GetOptions().Padmapper.ButtonComboForAction("StandGround");
		return StandToggle || IsControllerButtonComboPressed(standGroundCombo);
""", """		return StandToggle || PadStandGround();
""")
first = pad.index("	const auto &padmapper = GetOptions().Padmapper;\n\n	if (IsControllerButtonComboPressed(padmapper.ButtonComboForAction(\"AutomapMoveUp\")))")
last = pad.index("}\n\nvoid Movement(Player &player)")
pad = pad[:first] + "	// The map goes with the hero: the only stick is the one that walks.\n" + pad[last:]
pad = once(pad, "\nnamespace devilution {\n", "\n#include \"pad.h\"\n\nnamespace devilution {\n")

# Another way with the button held is another target, if there is somebody there; and the way that is pressed together with the button counts.
pad = once(pad, "		InvalidateTargets();\n\n		if (pcursmonst == -1 && ObjectUnderCursor == nullptr", "		InvalidateTargets();\n		TargetTurn();\n\n		if (pcursmonst == -1 && ObjectUnderCursor == nullptr")
pad = once(pad, "bool IsStandingGround()\n{\n", """/* The target that is held goes to whom the pad points at now; with nobody there it stays. */
void TargetTurn()
{
	const TargetAim aim = TargetAimGet();
	const int held = pcursmonst;

	if (leveltype == DTYPE_TOWN || IsNoneOf(LastPlayerAction, PlayerActionType::AttackMonsterTarget, PlayerActionType::SpellMonsterTarget) || !aim.pressed || held == -1
	    || AimHas(aim, Monsters[held].position.future))
		return;
	pcursmonst = -1;
	FindActor();
	if (pcursmonst == -1 || !AimHas(aim, Monsters[pcursmonst].position.future))
		pcursmonst = held;
}

/* Who is pointed at is being gone for, with the button held. */
bool TargetGoes()
{
	return leveltype != DTYPE_TOWN && ControllerActionHeld != GameActionType_NONE && pcursmonst != -1
	    && IsAnyOf(LastPlayerAction, PlayerActionType::AttackMonsterTarget, PlayerActionType::SpellMonsterTarget)
	    && AimHas(TargetAimGet(), Monsters[pcursmonst].position.future);
}

/* The target was looked for before this button, and maybe this direction, was pressed. */
void TargetFresh()
{
	if (leveltype == DTYPE_TOWN || !TargetAimGet().pressed)
		return;
	pcursmonst = -1;
	FindActor();
}

/* The button that attacks is a blow and is held: nobody is looked for (logic/pad.h's TargetSought). */
bool BlowHeld;

/* One blow, or arrow, to where the pad points or the hero faces. Who only talks is talked to: a blow does nothing to them. */
void BlowGo()
{
	const Player &me = *MyPlayer;
	const Point to = me.position.future + TargetAimGet().direction;
	const int monster = BlowFinds();

	if (monster != -1 && CanTalkToMonst(Monsters[monster]) && me.position.future.WalkingDistance(Monsters[monster].position.future) <= 1) {
		BlowHeld = false;
		NetSendCmdParam1(true, CMD_ATTACKID, monster);
		return;
	}
	NetSendCmdLoc(MyPlayerId, true, me.UsesRangedWeapon() ? CMD_RATTACKXY : CMD_SATTACKXY, to);
}

/* The button held gives one after another, and the step that the cross asks for doesn't take the place of any: true, there is one. */
bool BlowGoes()
{
	Player &me = *MyPlayer;

	if (TargetSought || leveltype == DTYPE_TOWN)
		return false;
	BlowHeld = BlowHeld && ControllerActionHeld == GameActionType_PRIMARY_ACTION;
	if (BlowHeld && me.destAction == ACTION_NONE && !me._pInvincible && me.CanChangeAction())
		BlowGo();
	return BlowHeld || IsAnyOf(me.destAction, ACTION_ATTACK, ACTION_RATTACK);
}

bool IsStandingGround()
{
""")

# The step that the cross asks for took the place of the blow, every tick: with the cross held towards a monster the hero walked round it.
pad = once(pad, "	if (PadMenuNavigatorActive || PadHotspellMenuActive || InGameMenu())\n		return;\n\n	if (GetLeftStickOrDPadGameUIHandler() == nullptr) {\n", "	if (PadMenuNavigatorActive || PadHotspellMenuActive || InGameMenu())\n		return;\n	if (TargetGoes() || BlowGoes())\n		return;\n\n	if (GetLeftStickOrDPadGameUIHandler() == nullptr) {\n")

# The people: the original took them from two steps, the last of its list first. Here the hero goes up to who is pointed at, or to the nearest,
# and the button that uses things talks too (https://github.com/cheviman/diablo-saturn/issues/10).
first = pad.index("void CheckTownersNearby()\n{")
last = pad.index("bool HasRangedSpell()\n{")
pad = pad[:first] + pad[last:]
towners_near = text_get("logic/fast/towners_near.inc") + "\n"
pad = once(pad, "void CheckMonstersNearby()\n{\n", towners_near + "void CheckMonstersNearby()\n{\n	if (!TargetSought && !HasRangedSpell()) {\n		pcursmonst = BlowFinds();\n		return;\n	}\n")
pad = once(pad, "	if (pcursitem != -1) {\n		NetSendCmdLocParam1(true, CMD_GOTOAGETITEM, cursPosition, pcursitem);\n	} else if (ObjectUnderCursor != nullptr) {\n		NetSendCmdLoc(MyPlayerId, true, CMD_OPOBJXY, cursPosition);\n",
	"	if (pcursitem != -1) {\n		NetSendCmdLocParam1(true, CMD_GOTOAGETITEM, cursPosition, pcursitem);\n	} else if (leveltype == DTYPE_TOWN && pcursmonst != -1) {\n		Interact();\n	} else if (ObjectUnderCursor != nullptr) {\n		NetSendCmdLoc(MyPlayerId, true, CMD_OPOBJXY, cursPosition);\n")

# What asked for a click (https://github.com/cheviman/diablo-saturn/issues/3). In the spell book, up and down go from a spell to another
# and A makes it the ready one.
pad = once(pad, "		if ((gbIsHellfire && SpellbookTab < 4) || (!gbIsHellfire && SpellbookTab < 3))\n			SpellbookTab++;\n	}\n",
	"		if ((gbIsHellfire && SpellbookTab < 4) || (!gbIsHellfire && SpellbookTab < 3))\n			SpellbookTab++;\n	}\n	SpellBookLineMove(dir.y == AxisDirectionY_UP ? -1 : dir.y == AxisDirectionY_DOWN ? 1 : 0);\n")
pad = once(pad, "			ReleaseChrBtns(false);\n		return;\n	}\n\n	Interact();\n", "			ReleaseChrBtns(false);\n		return;\n	}\n	if (SpellbookFlag) {\n		SpellBookTake();\n		return;\n	}\n\n	if (!TargetSought && leveltype != DTYPE_TOWN) {\n		BlowHeld = true;\n		BlowGo();\n		return;\n	}\n	TargetFresh();\n	Interact();\n")

# Telekinesis gave the mouse a cursor and waited. Here it takes what is the nearest: an item or an object first, for a monster can be hit.
pad = once(pad, "bool SpellHasActorTarget()\n{\n", """/* What telekinesis would be for, as if the mouse were on it; false, there is nothing. */
bool TelekinesisTarget()
{
	constexpr int Reach = 8;	/* what is on the screen */
	const Point from = MyPlayer->position.future;
	int best = Reach + 1;

	PlayerUnderCursor = nullptr;
	pcursmonst = -1;
	pcursitem = -1;
	ObjectUnderCursor = nullptr;
	if (leveltype == DTYPE_TOWN)
		return false;
	for (int y = from.y - Reach; y <= from.y + Reach; y++) {
		for (int x = from.x - Reach; x <= from.x + Reach; x++) {
			const Point tile { x, y };
			const int distance = from.WalkingDistance(tile);
			if (distance == 0 || distance >= best || !InDungeonBounds(tile) || (dFlags[x][y] & DungeonFlag::Lit) == DungeonFlag::None)
				continue;
			const int item = std::abs(dItem[x][y]) - 1;
			const bool isItem = item >= 0 && !Items[item].isEmpty() && Items[item].selectionRegion != SelectionRegion::None;
			Object *const object = isItem ? nullptr : FindObjectAtPosition(tile);
			/* A barrel is only broken by hand, and a door opens by itself to who walks to it. */
			if (!isItem && (object == nullptr || !object->canInteractWith() || object->IsDisabled() || object->_oBreak == 1 || object->_oDoorFlag))
				continue;
			/* What stands on the tile itself isn't in the way. */
			if (!LineClearMissile(from, tile + GetDirection(tile, from)))
				continue;
			best = distance;
			pcursitem = isItem ? item : -1;
			ObjectUnderCursor = object;
			cursPosition = tile;
		}
	}
	if (best <= Reach)
		return true;
	FindActor();
	return pcursmonst != -1;
}

bool SpellHasActorTarget()
{
""")
pad = once(pad, "	UpdateSpellTarget(myPlayer._pRSpell);\n	CheckPlrSpell(false);\n", """	if (spl == SpellID::Telekinesis && !TelekinesisTarget()) {
		myPlayer.Say(HeroSpeech::ICantCastThatHere);
		return;
	}

	UpdateSpellTarget(myPlayer._pRSpell);
	CheckPlrSpell(false);
""")
pad = once(pad, "	// While holding the button down we should retain target (but potentially lose it if it dies, goes out of view, etc)\n", """	/* The spell has been cast: it takes what there is now. */
	if (pcurs == CURSOR_TELEKINESIS) {
		if (TelekinesisTarget())
			DoTelekinesis();
		else
			NewCursor(CURSOR_HAND);
	}

	// While holding the button down we should retain target (but potentially lose it if it dies, goes out of view, etc)
""")
pad = once(pad, "bool IsMovementHandlerActive()\n", "bool TelekinesisTarget();\n\nbool IsMovementHandlerActive()\n")

# The inventory's B: gold opened a box to split it, which isn't drawn and has its figure typed; and a scroll that needs a monster did
# nothing and said nothing. It is made the ready spell, and C reads it when there is one.
pad = once(pad, """	Player &myPlayer = *MyPlayer;
	const Item &item = GetInventoryItem(myPlayer, pcursinvitem);
	if (item.isScroll()) {
		if (TargetsMonster(item._iSpell)) {
			return;
		}
""", """	Player &myPlayer = *MyPlayer;
	const Item &item = GetInventoryItem(myPlayer, pcursinvitem);
	if (item._itype == ItemType::Gold)
		return;
	if (item.isScroll()) {
		if (TargetsMonster(item._iSpell) || item._iSpell == SpellID::Telekinesis) {
			myPlayer._pRSpell = item._iSpell;
			myPlayer._pRSplType = SpellType::Scroll;
			return;
		}
""")

# The spell book's line that the pad is on.
book = text_get(SOURCE + "panels/spell_book.cpp")
book = once(book, "void CheckSBook()\n{\n", """namespace {

uint64_t SpellsKnown() { return InspectPlayer->_pMemSpells | InspectPlayer->_pISpells | InspectPlayer->_pAblSpells; }

bool LineHasSpell(int line)
{
	const SpellID spell = GetSpellFromSpellPage(SpellbookTab, line);
	return IsValidSpell(spell) && (SpellsKnown() & GetSpellBitmask(spell)) != 0;
}

} // namespace

int SpellBookLine;

void SpellBookLineMove(int step)
{
	constexpr int Lines = SpellBookPageEntries;
	int line = SpellBookLine < 0 ? 0 : SpellBookLine;

	/* No step: the page may be another one, or the hero may know another spell. */
	if (step == 0 && LineHasSpell(line)) {
		SpellBookLine = line;
		return;
	}
	for (int i = 0; i < Lines; i++) {
		line = (line + (step < 0 ? Lines - 1 : 1)) % Lines;
		if (LineHasSpell(line)) {
			SpellBookLine = line;
			return;
		}
	}
	SpellBookLine = -1;
}

bool SpellBookTake()
{
	SpellBookLineMove(0);
	if (SpellBookLine < 0 || IsInspectingPlayer())
		return false;

	Player &player = *InspectPlayer;
	const SpellID spell = GetSpellFromSpellPage(SpellbookTab, SpellBookLine);
	player._pRSpell = spell;
	player._pRSplType = (player._pAblSpells & GetSpellBitmask(spell)) != 0 ? SpellType::Skill
	    : (player._pISpells & GetSpellBitmask(spell)) != 0 ? SpellType::Charges : SpellType::Spell;
	RedrawEverything();
	return true;
}

void CheckSBook()
{
""")
book = once(book, "		yp += SpellBookDescription.height;\n	}\n}\n", """		yp += SpellBookDescription.height;
	}
#ifdef DIABLO_UI
	if (SpellBookLine >= 0)
		UnsafeDrawBorder2px(out, Rectangle { GetPanelPosition(UiPanels::Spell, { 7, 14 + SpellBookLine * SpellBookDescription.height }), Size { 306, 44 } }, PAL16_YELLOW + 2);
#endif
}
""")
book = once(book, "\nnamespace devilution {\n", "\n#include \"engine/palette.h\"\n#include \"engine/render/primitive_render.hpp\"\n#include \"pad.h\"\n\nnamespace devilution {\n")

files_write("patched-play", "play.patch", (("diablo.cpp", diablo), ("towners.cpp", towners), ("control/control_infobox.cpp", infobox), ("loadsave.cpp", save), ("controls/plrctrls.cpp", pad), ("panels/spell_book.cpp", book)))
