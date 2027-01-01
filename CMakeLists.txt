# Name:         CMakeLists.txt
# Description:  Diablo on the Saturn, the measuring disc: a dungeon at 640 x 448 on Janus, with the player's own data.
#   cmake -S . -B build -G Ninja --toolchain <Janus>/share/janus/cmake/sh2eb-elf.cmake -DJanus_DIR=<Janus>/share/janus/cmake
#   data/disc comes before: tools/mpq.py and tools/pack.py.
#   The target play_kit is the played disc without what is made of the player's spawn.mpq: tools/make_disc.py finishes it.
# Version:      0.2.0
# Created:      26-12-2026
# Modified:     31-12-2026 (0.2.0: the played disc's kit and its version)
# Author:       Sebastian Toyos

cmake_minimum_required(VERSION 3.21)
project(diablo_saturn LANGUAGES C CXX ASM)

find_package(Janus 0.1 REQUIRED)

saturn_add_disc(measure
	SOURCES src/main.c
	LIBRARIES layer2d
	FILES data/disc/SCENE.BIN data/disc/ANIM.BIN
	IP_TITLE "DIABLO MEASURE"
)
target_compile_options(measure PRIVATE -O2 -Wall -Wextra)

# The game's own logic, with no picture and no sound (logic/main.cpp says what it measures). DevilutionX's files as they are,
# in upstream/; data/disc/LOGIC.BIN is tools/packlogic.py's. The code and the state go in high work RAM, the constants and
# the heap in low, the files in the cartridge.
file(STRINGS logic/some.txt _logic_sources)
list(TRANSFORM _logic_sources PREPEND upstream/devilutionx/Source/)
# The faster path finder, enemy choice and walk tags: the same results (tests/path_same.sh, and the sums of logic/main.cpp).
option(LOGIC_FAST "The logic with patches/logic-fast.patch (tools/make_fast.py makes patched/)" ON)
if(LOGIC_FAST)
	list(TRANSFORM _logic_sources REPLACE "^upstream/devilutionx/Source/(engine/path|monster|player|levels/dun_tile_data)[.]cpp$" "patched/\\1.cpp")
endif()
# What a program made of the logic is compiled and linked with. Not all of it at -O2: it doesn't fit in high work RAM.
set(LOGIC_OPTIMIZE -Os CACHE STRING "How the logic is compiled: -Os or -O2")
set(_logic_low .rodata.*devilution* .rodata.*magic_enum* .rodata.*logic_run*)
# No program says in what folder it was made: assert's __FILE__ in DevilutionX's headers and sources.
add_compile_options("-fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=")
function(logic_target target)
	target_include_directories(${target} PRIVATE logic/shim logic upstream/devilutionx/Source upstream/devilutionx/3rdParty/tl)
	target_compile_definitions(${target} PRIVATE USE_SDL3 NONET NOSOUND UNPACKED_MPQS UNPACKED_SAVES DISABLE_DEMOMODE NDEBUG DVL_EXCEPTIONS=0
		DEVILUTIONX_RESAMPLER_SPEEX DEVILUTIONX_DEFAULT_RESAMPLER=Speex)
	target_compile_options(${target} PRIVATE ${LOGIC_OPTIMIZE} -w -ffunction-sections -fdata-sections
		$<$<COMPILE_LANGUAGE:CXX>:-std=gnu++23 -fno-rtti -fno-exceptions -fno-threadsafe-statics -fno-asynchronous-unwind-tables -include ${CMAKE_SOURCE_DIR}/logic/shim/prelude.h>)
	# The link compiles it all again: in eight pieces at once.
	target_link_options(${target} PRIVATE -flto=8 -Wl,--wrap=malloc -Wl,--wrap=free -Wl,--wrap=calloc -Wl,--wrap=realloc)
endfunction()

# The game that is played: the same sources with patches/play.patch over them (tools/make_play.py makes patched-play/), less the levels the
# shareware hasn't.
set(_play_sources ${_logic_sources})
file(STRINGS logic/play-without.txt _play_without)
foreach(_name ${_play_without})
	list(REMOVE_ITEM _play_sources upstream/devilutionx/Source/${_name})
endforeach()
file(GLOB_RECURSE _play_patched RELATIVE ${CMAKE_SOURCE_DIR}/patched-play CONFIGURE_DEPENDS patched-play/*.cpp)
option(PLAY_UI "The original's panels too (game/ui.cpp, tools/make_ui.py)" OFF)
set(_play_panels)
if(PLAY_UI)
	set(_play_panels game/ui.cpp)
	set(_play_panel_file data/disc/UI.BIN)
	file(STRINGS logic/ui-sources.txt _ui_sources REGEX "^[^#]")
	list(TRANSFORM _ui_sources PREPEND upstream/devilutionx/Source/)
	list(APPEND _play_sources ${_ui_sources})
	list(REMOVE_DUPLICATES _play_sources)
else()
	set(_play_patched diablo.cpp towners.cpp loadsave.cpp controls/plrctrls.cpp panels/spell_book.cpp)
endif()
foreach(_name ${_play_patched})
	list(REMOVE_ITEM _play_sources upstream/devilutionx/Source/${_name} patched/${_name})
	list(APPEND _play_sources patched-play/${_name})
endforeach()

set(_logic_sources ${_logic_sources} logic/base.cpp logic/main.cpp logic/assets.cpp logic/language.cpp logic/inflate.cpp logic/stubs.cpp logic/saturn.c)
saturn_add_disc(logic
	SOURCES ${_logic_sources} logic/nopicture.cpp
	FILES data/disc/LOGIC.BIN
	IP_TITLE "DIABLO LOGIC"
	IP_MASTER_STACK_ADDR 0x06100000
	IP_MASTER_STACK_SIZE 0x10000
	LOW_WORK_RAM_SECTIONS ${_logic_low}
)
logic_target(logic)

# The logic with its picture (game/): the level's own art out of the cartridge, tools/packart.py's files. What the game keeps for the town,
# the network and the menus goes to low work RAM, so that the picture's state fits in high.
file(GLOB _all_art RELATIVE ${CMAKE_SOURCE_DIR} CONFIGURE_DEPENDS data/disc/art/*)
# This disc has the one level that is measured; the played one, all but its two files.
set(_game_art ${_all_art})
list(FILTER _game_art EXCLUDE REGEX "/(HERO_.*|TOWN.*|ITEMS|MISSILE.*|SCREEN[0-9])[.]")
set(_play_art ${_all_art})
list(FILTER _play_art EXCLUDE REGEX "/(HERO|SCREEN)[.]")
set(_picture_low .bss.*WitchItems* .bss.*SmithItems* .bss.*HealerItems* .bss.*PremiumItems* .bss.*TextLine* .bss.*PriorityBuffer*
	.bss.*PackedPlayerBuffer* .bss.*sgRecvBuf* .bss.*GetOptions* .bss.*itemrecord* .bss.*AutomapView* .bss.*AutomapTypeTiles* .bss.*panelEntries*)
saturn_add_disc(game
	SOURCES ${_logic_sources} game/scene.cpp game/view.c game/chart.c game/art.c
	LIBRARIES layer2d
	FILES data/disc/LOGIC.BIN ${_game_art}
	IP_TITLE "DIABLO"
	IP_MASTER_STACK_ADDR 0x06100000
	IP_MASTER_STACK_SIZE 0xA000
	LOW_WORK_RAM_SECTIONS ${_logic_low} ${_picture_low}
)
logic_target(game)
target_compile_definitions(game PRIVATE LOGIC_PICTURE)
set_source_files_properties(game/view.c game/chart.c game/title.c game/still.c game/bitmap.c game/art.c game/sound.c PROPERTIES COMPILE_OPTIONS "-O2;-Wall;-Wextra")
set_source_files_properties(game/scene.cpp PROPERTIES COMPILE_OPTIONS "-O2")
# Only what a tick spends its time in.
set(LOGIC_HOT "" CACHE STRING "How the files a tick spends its time in are compiled, such as -O2; empty, as the rest")
if(LOGIC_HOT)
	set(_logic_hot ${_logic_sources})
	list(FILTER _logic_hot INCLUDE REGEX "/(engine/path|monster|player|lighting|levels/tile_properties|objects|vision|engine/animationinfo)[.]cpp$")
	set_source_files_properties(${_logic_hot} PROPERTIES COMPILE_OPTIONS "${LOGIC_HOT}")
endif()

# The game (logic/play.cpp). PLAY_PADS is a file of buttons that are pressed in the player's place, for the checks (tools/pads.py).
set(PLAY_PADS "" CACHE STRING "A PADS.BIN to play by itself, or empty")
set(PLAY_LEVEL 0 CACHE STRING "The level the hero starts on: 0 is the town")
# The seed, the pad and the sums that tools/drive.py and tests/play/replay.sh need, and the figures: they take time and memory, so the disc
# to play is made without them.
option(PLAY_SAY "The played game says what the checks read" OFF)
option(PLAY_ACTIONS "The played game is played by tests/play/actions.cpp (tests/play/drive-actions.sh)" OFF)
option(PLAY_SOUND_SAY "The played game says each sound it asks for (tests/sound/game.py)" OFF)
# Code that runs between levels, in a shop or at the start.
# The HUD's plane is only copied from; the items are read a few at a time.
set(_play_cold .bss.*play_log* .bss.*FindMeleeTarget* .bss.*HudDots* .bss.*devilution5ItemsE* .bss.*PlayerItems*)
file(STRINGS logic/play-cold.txt _cold_names)
foreach(_name ${_cold_names})
	list(APPEND _play_cold .text.*${_name}*)
endforeach()
# And the words of the asserts of Janus's planes and list. The disc to play has none (_play_asserts).
list(APPEND _play_cold .rodata.*plane_layer_set* .rodata.*plane_banks_set* .rodata.*_sprite_refuse* .rodata.*draw_list_* .rodata.*bitmap_*
	.rodata.*_sprite_rules* .rodata._init.* .rodata.*vdp2_scrn_* .rodata.*_points_refuse* .rodata.*_room_refuse* .rodata.*_run_put* .rodata.*_things_place*
	.rodata.*fade_start* .rodata.*title_run* .rodata.*scu_dma_config_buffer*)
# The disc to play has Janus's asserts without their words: one that fails stops the program all the same.
set(_play_asserts QUIET)
if(PLAY_SAY OR PLAY_SOUND_SAY)
	set(_play_asserts WORDS)
	# These discs have no room for all of the map's code: what runs once a level, or only in a window, goes to the slow memory.
	list(APPEND _play_cold .text.*ArrowDraw* .text.*chart_start* .text.*chart_init* .text.*ChartStart* .bss.*CursorSave*)
endif()
file(GLOB _play_sound CONFIGURE_DEPENDS data/disc/sound/*.SND data/disc/sound/SFX.BIN)
# What goes in the package as it is: DevilutionX's tables, its translation and this port's words, and our splash. The rest is Blizzard's, made
# on the player's computer (tools/make_disc.py), and the kit has only its names.
set(_play_own data/disc/TABLES.BIN data/disc/SPLASH.BIN data/disc/SPANISH.BIN)
set(_play_made data/disc/LOGIC2.BIN data/disc/FIRE.BIN data/disc/TITLE.BIN data/disc/CUT0.BIN data/disc/CUT1.BIN data/disc/CUT2.BIN
	${_play_panel_file} ${_play_art} ${_play_sound})
foreach(_name NOCART NOROOM NOFORMAT NOSAVE NOREAD)
	list(APPEND _play_made data/disc/${_name}.EN data/disc/${_name}.ES)
endforeach()
set(_play_made_names)
foreach(_file ${_play_made})
	get_filename_component(_name "${_file}" NAME)
	list(APPEND _play_made_names ${_name})
endforeach()
# The disc's own header (IP.BIN): the version is of the form Vn.nnn there.
set(PLAY_VERSION V1.001 CACHE STRING "The played disc's version")
set(PLAY_DATE 20270101 CACHE STRING "The day of that version")
saturn_add_disc(play
	SOURCES ${_play_sources} logic/base.cpp logic/play.cpp logic/kept.cpp logic/choices.cpp logic/sounds.cpp game/sound.c logic/pad.cpp logic/store.cpp logic/noscreen.cpp logic/assets.cpp logic/language.cpp logic/inflate.cpp
		logic/stubs.cpp logic/saturn.c game/scene.cpp game/view.c game/chart.c game/art.c game/title.c game/still.c game/bitmap.c ${_play_panels}
		$<$<BOOL:${PLAY_ACTIONS}>:tests/play/actions.cpp>
	LIBRARIES layer2d bcl
	ASSERTS ${_play_asserts}
	FILES ${_play_own} ${_play_made} ${PLAY_PADS}
	PLAYER_FILES ${_play_made_names}
	AUDIO_TRACKS data/disc/sound/tracks/TOWN.WAV data/disc/sound/tracks/DUNGEON.WAV data/disc/sound/tracks/INTRO.WAV
	PLAYER_TRACKS TOWN.WAV DUNGEON.WAV INTRO.WAV
	IP_TITLE "DIABLO"
	IP_VERSION ${PLAY_VERSION}
	IP_RELEASE_DATE ${PLAY_DATE}
	IP_MASTER_STACK_ADDR 0x06100000
	IP_MASTER_STACK_SIZE 0xA000
	LOW_WORK_RAM_SECTIONS ${_logic_low} ${_picture_low} ${_play_cold}
)
logic_target(play)
target_compile_options(play PRIVATE "$<$<COMPILE_LANGUAGE:C>:SHELL:-include ${CMAKE_CURRENT_SOURCE_DIR}/logic/said.h>")
saturn_add_sound_driver(play)
target_compile_definitions(play PRIVATE LOGIC_PICTURE LOGIC_PLAY PLAY_LEVEL=${PLAY_LEVEL} $<$<BOOL:${PLAY_UI}>:DIABLO_UI> $<$<BOOL:${PLAY_SOUND_SAY}>:SOUND_SAY>
	$<$<BOOL:${PLAY_ACTIONS}>:PLAY_ACTIONS>
	$<$<NOT:$<OR:$<BOOL:${PLAY_SAY}>,$<BOOL:${PLAY_SOUND_SAY}>>>:LOGIC_QUIET>)
target_include_directories(play PRIVATE game)
if(LOGIC_HOT)
	set(_play_hot ${_play_sources})
	list(FILTER _play_hot INCLUDE REGEX "/(engine/path|monster|player|lighting|levels/tile_properties|objects|vision|engine/animationinfo)[.]cpp$")
	set_source_files_properties(${_play_hot} PROPERTIES COMPILE_OPTIONS "${LOGIC_HOT}")
endif()

# The title by itself
# game/title.h's screen alone, with the data tools/packtitle.py makes (src/title_main.c).
saturn_add_disc(title
	SOURCES src/title_main.c game/title.c game/bitmap.c
	LIBRARIES layer2d bcl
	FILES data/disc/TITLE.BIN
	IP_TITLE "DIABLO TITLE"
)
target_include_directories(title PRIVATE game src)
target_compile_options(title PRIVATE -O2 -Wall -Wextra)
