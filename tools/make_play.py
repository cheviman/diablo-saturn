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
# The map isn't drawn: what is known of a level is still kept, and saved with it.
diablo = once(diablo, "	InitAutomap();\n", "	if (!HeadlessMode)\n		InitAutomap();\n	else\n		memset(AutomapView, 0, sizeof(AutomapView));\n")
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
infobox = once(infobox, '#include "control.hpp"\n#include "control_panel.hpp"\n', '#include "control/control.hpp"\n#include "control/control_panel.hpp"\n')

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
first = pad.index("void FindMeleeTarget()\n{")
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

files_write("patched-play", "play.patch", (("diablo.cpp", diablo), ("towners.cpp", towners), ("control/control_infobox.cpp", infobox), ("loadsave.cpp", save), ("controls/plrctrls.cpp", pad)))
