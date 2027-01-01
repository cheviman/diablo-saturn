/**
 *    Name:         scene.cpp
 *    Description:  The game's state to the view: which picture each one that stands on the level has now, where, and in which light, as
 *                  DevilutionX's scrollrt.cpp draws it; and the clock, 20 ticks a second with as many frames between them as fit. It
 *                  reads the state and changes nothing of it: logic/main.cpp's sums are the PC's with the picture too.
 *    Version:      0.2.0
 *    Created:      26-12-2026
 *    Modified:     30-12-2026 (0.1.1: the walk between two ticks and the ticks go by one clock);
 *                  01-01-2027 (0.2.0: the map over the game)
 *    Author:       Sebastian Toyos
 *
 *    //? Not drawn: petrified monsters' colours and the golem. Both come by spells that the shareware's two levels don't give.
 */
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

#include "control/control.hpp"
#include "dead.h"
#include "engine/load_file.hpp"
#include "items.h"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "missiles.h"
#include "monster.h"
#include "nthread.h"
#include "objects.h"
#include "player.h"
#include "tables/misdat.h"
#include "tables/monstdat.h"
#include "tables/objdat.h"
#include "tables/townerdat.hpp"
#include "towners.h"

#include <janus/fs/cd/cdfs.h>

#include "platform.h"

#ifdef LOGIC_PLAY
#include "sound.h"
#endif
#include "view.h"
#ifdef DIABLO_UI
#include "automap.h"
#include "pad.h"
#include "ui.h"

namespace devilution {
/* patched-play/automap.cpp's (tools/make_ui.py). */
extern void AutomapBlockDraw(const Surface &out, Point corner);
extern void AutomapArrowDraw(const Surface &out, Direction direction);
} // namespace devilution
#endif

namespace devilution {
namespace {

constexpr int Graphics = 6;	/* MonsterGraphic's */
constexpr int Directions = 8;
constexpr int KindsMost = 16;
constexpr int CorpsesMost = 24;
constexpr uint8_t LightDark = 15;

/* Where a thing's tile may be from the view's middle for some of it to be seen: the view's edge, and a picture's largest reach. */
constexpr int ReachX = 320 + 64 + 32;
constexpr int ReachUp = 208 + 48;
constexpr int ReachDown = 240 + 96;

/* The numbers the view knows each one by. */
constexpr unsigned NumberMonsters = 1;
constexpr unsigned NumberObjects = NumberMonsters + MaxMonsters;
constexpr unsigned NumberItems = NumberObjects + MAXOBJECTS;
constexpr unsigned NumberMissiles = NumberItems + MAXITEMS + 1;
constexpr unsigned NumbersMissiles = 200;
constexpr unsigned NumberCorpses = NumberMissiles + NumbersMissiles;
constexpr unsigned NumbersCorpses = VIEW_NUMBERS - NumberCorpses;

/* What is on one tile, from the back to the front (DrawDungeon's order). */
enum { RankMissileBehind, RankCorpse, RankObjectBehind, RankItemBehind, RankPlayer, RankMonster, RankMissile, RankObjectFront, RankItem, Ranks };

/* The game has its monsters' sprites by pointer. These stand for them: eight places and nothing in them, and from where a pointer is
 * come the kind, the graphic and the direction. */
struct Sheet {
	uint32_t places[Directions];	/* little-endian, the format's */
	uint8_t lists[Directions];
};

struct Kind {
	art_t art;
	const art_animation_t *animations[Graphics];
	const uint8_t *table;
};

Sheet (*Sheets)[Graphics];
Kind *Kinds;
unsigned KindCount;
art_t HeroArt, ObjectArt, ItemArt, TownerArt, MissileArts[2];
constexpr int ItemKinds = 43;
constexpr int MissileKinds = 64;
const art_animation_t *ItemAnimations[ItemKinds];
struct {
	const art_t *art;
	const art_animation_t *animation;
} MissileAnimations[MissileKinds];
uint8_t HeroLook;	/* what the hero holds in the pictures that are in the cartridge */
const uint8_t *HeroFile;
bool Drawn;	/* there is a level in the view */
const art_animation_t *HeroAnimations[7];
const art_animation_t **ObjectAnimations;

struct Lying {
	uint8_t x, y, value;
} Lyings[CorpsesMost];
unsigned LyingCount;

/* The clock, in fields: 3 a tick. */
constexpr uint32_t FieldsTick = 3;
constexpr uint32_t FieldsFrame = 2;
constexpr unsigned TicksTogether = 3;
uint32_t Started, Ticks, Together, Told, Lost;	/* Told: the ticks since the last frame that the view knows of */
uint32_t SceneField;
bool Open;	/* a frame has started and not ended */
uint32_t ShownField;

int CameraX, CameraY;
#ifdef LOGIC_PLAY
constexpr int PanelShift = 160, PanelSlide = 16;
int CameraShift;
#endif

enum { HeroStand, HeroWalk, HeroAttack, HeroHit, HeroBlock, HeroDeath, HeroSpell };
const char *const HeroNames[] = { "as", "aw", "at", "ht", "bl", "dt", "lm" };
/* wl<look>'s last letter, by PlayerWeaponGraphic. */
const char HeroLooks[] = "nusdbamht";
/* The largest of the files, in whole sectors: another look goes in the same place. */
constexpr uint32_t HeroRoom = 298 * 2048;
/* A drawing of the panels that takes longer is told of: a third of a frame. */
constexpr uint32_t PanelsLong = 11000;
/* The most that a level's tiles keep of the cartridge, over 100,000 seeds (409,600; tools/room.py), with room to spare: they are read
 * before the monsters, and what they will keep isn't known before. */
constexpr uint32_t TilesKeptMost = 0x65000;
/* Low work RAM that stays free when a level takes more of it than the plan below: 106 KB are left after a level is loaded, of the 232
 * there are before its tiles. */
constexpr uint32_t LeftLeast = 0x28000;
/* An art file's two tables (art.c). */
constexpr uint32_t ArtTables = 2 * ART_CODES * sizeof(uint32_t);
/* The cathedral's pieces that objects.cpp's doors put in the map when they open. */
constexpr uint16_t DoorPieces = 391, DoorPiecesEnd = 412;

/* items.cpp's ItemDropNames, which only it sees. */
const char *const ItemNames[ItemKinds] = { "armor2", "axe", "fbttle", "bow", "goldflip", "helmut", "mace", "shield", "swrdflip", "rock", "cleaver",
	"staff", "ring", "crownf", "larmor", "wshield", "scroll", "fplatear", "fbook", "food", "fbttlebb", "fbttledy", "fbttleor", "fbttlebr",
	"fbttlebl", "fbttleby", "fbttlewh", "fbttledb", "fear", "fbrain", "fmush", "innsign", "bldstn", "fanvil", "flazstaf", "bombs1", "halfps1",
	"wholeps1", "runes1", "teddys1", "cows1", "donkys1", "mooses1" };

int HeroGraphic(const Player &player)
{
	switch (player._pmode) {
	case PM_WALK_NORTHWARDS:
	case PM_WALK_SOUTHWARDS:
	case PM_WALK_SIDEWAYS:
		return HeroWalk;
	case PM_ATTACK:
	case PM_RATTACK:
		return HeroAttack;
	case PM_BLOCK:
		return HeroBlock;
	case PM_GOTHIT:
		return HeroHit;
	case PM_DEATH:
		return HeroDeath;
	case PM_SPELL:
		return HeroSpell;
	default:
		return HeroStand;
	}
}

/* GetOffsetForWalking (scrollrt.cpp): the part of the way to the next tile, by the animation's. */
void WalkAdd(int *left, int *top, const AnimationInfo &info, Direction direction)
{
	static constexpr int8_t Way[8][2] = { { 0, 32 }, { -32, 16 }, { -64, 0 }, { -32, -16 }, { 0, -32 }, { 32, -16 }, { 64, 0 }, { 32, 16 } };
	const int progress = info.getAnimationProgress();

	*left += Way[static_cast<int>(direction)][0] * progress / AnimationInfo::baseValueFraction;
	*top += Way[static_cast<int>(direction)][1] * progress / AnimationInfo::baseValueFraction;
}

bool InView(int left, int top)
{
	const int x = left + 32 - CameraX, y = top + 16 - CameraY;

	return x > -ReachX && x < ReachX && y > -ReachUp && y < ReachDown;
}

void ThingAdd(unsigned number, int x, int y, int rank, int left, int top, const art_t *art, const art_animation_t *animation, int direction,
    int frame, const uint8_t *table)
{
	if (animation == nullptr || frame < 0 || frame >= animation->count)
		return;

	view_thing_t *thing = view_thing_add();
	if (thing == nullptr)
		return;
	thing->art = art;
	thing->animation = animation;
	thing->frame = &animation->frames[(direction < animation->directions ? direction * animation->count : 0) + frame];
	thing->table = table;
	thing->left = static_cast<int16_t>(left);
	thing->top = static_cast<int16_t>(top);
	thing->number = static_cast<uint16_t>(number);
	thing->order = static_cast<uint16_t>((x + y) * Ranks + rank);
	thing->x = static_cast<uint8_t>(x);
	thing->y = static_cast<uint8_t>(y);
}

/* A walk to the south or to the east is drawn from the tile it goes to, so that what is on the way there doesn't cover it. */
bool IsDrawnAhead(Direction direction)
{
	return direction == Direction::South || direction == Direction::SouthWest || direction == Direction::SouthEast || direction == Direction::East;
}

void HeroAdd()
{
	const Player &player = *MyPlayer;
	Point tile = player.position.tile;
	int left = view_left(tile.x, tile.y), top = view_top(tile.x, tile.y);

	if (player.isWalking()) {
		WalkAdd(&left, &top, player.AnimInfo, player._pdir);
		if (IsDrawnAhead(player._pdir))
			tile = player.position.future;
	}
	CameraX = left + 32;
#ifdef LOGIC_PLAY
	/* A side panel covers half of the view: the hero is in the middle of the other half, as in the original. It gets there in ten
	 * frames, for the ring's sake: at once it would be a quarter of the ring to draw. */
	const int side = IsLeftPanelOpen() == IsRightPanelOpen() ? 0 : (IsLeftPanelOpen() ? -PanelShift : PanelShift);
	CameraShift += std::clamp(side - CameraShift, -PanelSlide, PanelSlide);
	CameraX += CameraShift;
#endif
	CameraY = top + 16;
	view_camera_set(CameraX, CameraY);
#ifdef DIABLO_UI
	/* The chart's scale is a quarter of the view's, and the town's big tiles begin 8 of the level's before a dungeon's. */
	constexpr int TileMiddle = 4;	/* from the hero's place to the middle of its big tile, down */
	const int edge = leveltype == DTYPE_TOWN ? 8 : 16;
	view_chart_set(MapOver, CHART_TILE_X(0, 0) + (CameraX - CameraShift - 32 - view_left(0, 0)) / 4,
	    CHART_TILE_Y(0, 0) + (CameraY - 16 - view_top(0, 0)) / 4 - edge * 8 - TileMiddle, 320 - CameraShift, 208, static_cast<uint32_t>(player._pdir));
#endif
	/* The hero's own light is always on it. */
	ThingAdd(0, tile.x, tile.y, RankPlayer, left, top, &HeroArt, HeroAnimations[HeroGraphic(player)], static_cast<int>(player._pdir),
	    player.AnimInfo.getFrameToUseForRendering(), view_lights());
}

/* The kind, the graphic and the direction of a stand-in's list. */
const art_animation_t *AnimationOf(const uint8_t *list, const Kind **kind, int *direction)
{
	const uintptr_t at = reinterpret_cast<uintptr_t>(list) - reinterpret_cast<uintptr_t>(Sheets);
	const unsigned sheet = at / sizeof(Sheet);

	if (sheet >= KindCount * Graphics)
		return nullptr;
	*kind = &Kinds[sheet / Graphics];
	*direction = static_cast<int>(at - sheet * sizeof(Sheet) - offsetof(Sheet, lists));
	return (*kind)->animations[sheet % Graphics];
}

const uint8_t *TableAt(const uint8_t *tables, uint8_t light)
{
	return tables + VIEW_LEVEL(light) * VIEW_COLOURS;
}

/* The towners' files, by _talker_id. */
const char *TownerName(_talker_id type)
{
	switch (type) {
	case TOWN_SMITH: return "smithn";
	case TOWN_HEALER: return "healer";
	case TOWN_DEADGUY: return "deadguy";
	case TOWN_TAVERN: return "twnfn";
	case TOWN_STORY: return "strytell";
	case TOWN_DRUNK: return "twndrunk";
	case TOWN_WITCH: return "witch";
	case TOWN_BMAID: return "wmnn";
	case TOWN_PEGBOY: return "pegkid1";
	default: return "cow";
	}
}

struct Standing {
	const art_animation_t *animation;
	int direction;
} Standings[20];

/* Which picture each has: they are the same ones as long as the hero is in the town. */
void TownersFind()
{
	for (size_t i = 0; i < Towners.size() && i < std::size(Standings); i++) {
		Standings[i] = { art_animation_find(&TownerArt, TownerName(Towners[i]._ttype)), 0 };
		if (Towners[i]._ttype != TOWN_COW)
			continue;
		for (const TownerDataEntry &entry : TownersDataEntries)
			if (entry.type == TOWN_COW && entry.position == Towners[i].position)
				Standings[i].direction = static_cast<int>(entry.direction);
	}
}

void TownersAdd()
{
	for (size_t i = 0; i < Towners.size() && i < std::size(Standings); i++) {
		const Towner &towner = Towners[i];
		const Point tile = towner.position;
		const int left = view_left(tile.x, tile.y), top = view_top(tile.x, tile.y);

		if (InView(left, top))
			ThingAdd(NumberMonsters + i, tile.x, tile.y, RankMonster, left, top, &TownerArt, Standings[i].animation, Standings[i].direction, towner._tAnimFrame,
			    view_lights());
	}
}

void ItemsAdd()
{
	for (int i = 0; i < ActiveItemCount; i++) {
		const int id = ActiveItems[i];
		const Item &item = Items[id];
		const Point tile = item.position;
		const int left = view_left(tile.x, tile.y), top = view_top(tile.x, tile.y);

		if (!InView(left, top) || dLight[tile.x][tile.y] >= LightDark)
			continue;

		const int kind = item._iCurs < ItemCAnimTblSize ? ItemCAnimTbl[item._iCurs] : 0;
		ThingAdd(NumberItems + id, tile.x, tile.y, item._iPostDraw ? RankItem : RankItemBehind, left, top, &ItemArt, ItemAnimations[kind], 0,
		    item.AnimInfo.currentFrame, TableAt(view_lights(), dLight[tile.x][tile.y]));
	}
}

/* UpdateMissileRendererData (scrollrt.cpp), with nothing written in the missile. */
void MissilesAdd()
{
	unsigned count = 0;

	for (const Missile &missile : Missiles) {
		const unsigned number = NumberMissiles + count++ % NumbersMissiles;
		const auto graphic = static_cast<size_t>(missile._miAnimType);

		if (!missile._miDrawFlag || graphic >= MissileKinds || MissileAnimations[graphic].animation == nullptr)
			continue;

		Point tile = missile.position.tile;
		Displacement offset = missile.position.offset;
		if (GetMissileData(missile._mitype).movementDistribution != MissileMovementDistribution::Disabled && missile.position.velocity != Displacement {}) {
			const Displacement travelled {
				(missile.position.traveled.deltaX + missile.position.velocity.deltaX / AnimationInfo::baseValueFraction * ProgressToNextGameTick) >> 16,
				(missile.position.traveled.deltaY + missile.position.velocity.deltaY / AnimationInfo::baseValueFraction * ProgressToNextGameTick) >> 16
			};
			const Displacement tiles = travelled.screenToMissile();
			const Point ahead = Point { missile.position.start } + tiles;

			if (ahead == tile || (InDungeonBounds(ahead) && !TileHasAny(ahead, TileProperties::Solid | TileProperties::BlockMissile))) {
				tile = ahead;
				offset = travelled + tiles.worldToScreen();
			}
		}

		const int left = view_left(tile.x, tile.y) + offset.deltaX, top = view_top(tile.x, tile.y) + offset.deltaY;
		if (!InDungeonBounds(tile) || !InView(left, top))
			continue;
		ThingAdd(number, tile.x, tile.y, missile._miPreFlag ? RankMissileBehind : RankMissile, left, top, MissileAnimations[graphic].art,
		    MissileAnimations[graphic].animation, missile.getFrameGroupRaw(), missile._miAnimFrame - 1,
		    TableAt(view_lights(), missile._miLightFlag ? 0 : dLight[tile.x][tile.y]));
	}
}

/* A unique monster has colours of its own, that no light dims (DrawMonster). They are the level's few, made as each is first seen. */
constexpr unsigned UniquesMost = 8;
struct Unique {
	const uint8_t *colours;
	uint8_t table[VIEW_COLOURS];
} *Uniques;
unsigned UniqueCount;

const uint8_t *UniqueTable(const uint8_t *colours)
{
	for (unsigned i = 0; i < UniqueCount; i++)
		if (Uniques[i].colours == colours)
			return Uniques[i].table;
	if (Uniques == nullptr)
		Uniques = static_cast<Unique *>(std::malloc(UniquesMost * sizeof(Unique)));
	if (Uniques == nullptr || UniqueCount == UniquesMost)
		return nullptr;

	Unique &one = Uniques[UniqueCount++];
	one.colours = colours;
	for (int i = 0; i < VIEW_COLOURS; i++)
		one.table[i] = view_lights()[colours[i]];
	return one.table;
}

/* The kind's colours in the tile's light, or its own. */
const uint8_t *MonsterTable(const uint8_t *own, const Kind *kind, uint8_t light)
{
	const uint8_t *const table = own != nullptr ? UniqueTable(own) : nullptr;

	return table != nullptr ? table : TableAt(kind->table, light);
}

void MonstersAdd()
{
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		const unsigned id = ActiveMonsters[i];
		const Monster &monster = Monsters[id];
		Point tile = monster.position.tile;
		int left = view_left(tile.x, tile.y), top = view_top(tile.x, tile.y);

		if (!InView(left, top) || !IsTileLit(tile) || (monster.flags & MFLAG_HIDDEN) != 0 || !monster.animInfo.sprites)
			continue;
		if (monster.isWalking()) {
			WalkAdd(&left, &top, monster.animInfo, monster.direction);
			if (IsDrawnAhead(monster.direction))
				tile = monster.position.future;
		}
		const Kind *kind;
		int direction;
		const art_animation_t *animation = AnimationOf(monster.animInfo.sprites->data(), &kind, &direction);
		if (animation == nullptr)
			continue;
		ThingAdd(NumberMonsters + id, tile.x, tile.y, RankMonster, left, top, &kind->art, animation, direction,
		    monster.animInfo.getFrameToUseForRendering(), MonsterTable(monster.uniqueMonsterTRN.get(), kind, dLight[tile.x][tile.y]));
	}
}

void ObjectsAdd()
{
	for (int i = 0; i < ActiveObjectCount; i++) {
		const int id = ActiveObjects[i];
		const Object &object = Objects[id];
		const Point tile = object.position;
		const int left = view_left(tile.x, tile.y), top = view_top(tile.x, tile.y);

		if (!InView(left, top) || dLight[tile.x][tile.y] >= LightDark)
			continue;
		ThingAdd(NumberObjects + id, tile.x, tile.y, object._oPreFlag ? RankObjectBehind : RankObjectFront, left, top, &ObjectArt,
		    ObjectAnimations[AllObjects[object._otype].ofindex], 0, static_cast<int>(object._oAnimFrame) - 1,
		    TableAt(view_lights(), object.applyLighting ? dLight[tile.x][tile.y] : 0));
	}
}

/* The dead in the view, looked for once a tick: they are marks on the tiles. */
void CorpsesFind()
{
	const Point hero = MyPlayer->position.tile;

	LyingCount = 0;
	for (int sum = -14; sum <= 17; sum++) {
		for (int across = -14 + ((sum + 14) & 1); across <= 14; across += 2) {
			const int x = hero.x + (sum + across) / 2, y = hero.y + (sum - across) / 2;
			if (static_cast<unsigned>(x) >= MAXDUNX || static_cast<unsigned>(y) >= MAXDUNY || dCorpse[x][y] == 0 || LyingCount == CorpsesMost)
				continue;
			Lyings[LyingCount++] = { static_cast<uint8_t>(x), static_cast<uint8_t>(y), static_cast<uint8_t>(dCorpse[x][y]) };
		}
	}
}

void CorpsesAdd()
{
	for (unsigned i = 0; i < LyingCount; i++) {
		const Lying &one = Lyings[i];
		const Corpse &corpse = Corpses[(one.value & 0x1F) - 1];
		const int left = view_left(one.x, one.y), top = view_top(one.x, one.y);

		if (!InView(left, top) || dLight[one.x][one.y] >= LightDark || !corpse.sprites)
			continue;
		const Kind *kind;
		int direction;
		const art_animation_t *animation = AnimationOf(corpse.spritesForDirection(static_cast<Direction>(one.value >> 5)).data(), &kind, &direction);
		if (animation == nullptr)
			continue;
		ThingAdd(NumberCorpses + (one.x * VIEW_MAP + one.y) % NumbersCorpses, one.x, one.y, RankCorpse, left, top, &kind->art, animation, direction,
		    corpse.frame, MonsterTable(corpse.translationPaletteIndex != 0 ? Monsters[corpse.translationPaletteIndex - 1].uniqueMonsterTRN.get() : nullptr,
		        kind, dLight[one.x][one.y]));
	}
}

/* Between two ticks everything goes on by the part of the next one that has passed. */
void FrameStart()
{
	/* By the field the last frame was shown at, as the ticks are: with the field of now, a frame that took one to get ready had its next
	 * tick run early, and the one after it was before that tick. The hero went a tile's sixth ahead and back, one frame in three. */
	const int32_t since = std::max<int32_t>(static_cast<int32_t>(ShownField - Started - (Ticks != 0 ? Ticks - 1 : 0) * FieldsTick), 0);

	ProgressToNextGameTick = static_cast<uint8_t>(std::min<int32_t>(since * AnimationInfo::baseValueFraction / static_cast<int32_t>(FieldsTick), AnimationInfo::baseValueFraction - 1));
	HeroAdd();
	CorpsesAdd();
	/* The town has no objects, but the list is still the last level's: nothing empties it, as the original looks for them by the map. */
	if (leveltype == DTYPE_TOWN) {
		TownersAdd();
	} else {
		ObjectsAdd();
		MonstersAdd();
	}
	ItemsAdd();
	MissilesAdd();
	view_frame_start();
	ProgressToNextGameTick = 0;	/* as the logic by itself has it */
}

#ifdef DIABLO_UI
/* The map over the game, as the original draws it. */
void ChartDraw(uint8_t *dots, int32_t left, int32_t top)
{
	SDL_Surface surface = {};
	surface.w = surface.h = surface.pitch = CHART_BLOCK;
	surface.pixels = dots;
	AutomapBlockDraw(Surface(&surface, SDL_Rect { 0, 0, CHART_BLOCK, CHART_BLOCK }), { left, top });
}

uint16_t ChartState(uint32_t x, uint32_t y)
{
	return AutomapView[x][y] == 0 ? 0 : static_cast<uint16_t>(AutomapView[x][y] << 8 | dungeon[x][y]);
}

void ChartStart()
{
	static constexpr chart_source_t Source = { ChartDraw, ChartState };
	for (uint32_t i = 0; i < CHART_ARROWS; i++) {
		SDL_Surface surface = {};
		surface.w = surface.pitch = CHART_ARROW_WIDTH;
		surface.h = CHART_ARROW_HEIGHT;
		surface.pixels = view_arrow_dots(i);
		std::memset(surface.pixels, 0, CHART_ARROW_WIDTH * CHART_ARROW_HEIGHT);
		AutomapArrowDraw(Surface(&surface, SDL_Rect { 0, 0, CHART_ARROW_WIDTH, CHART_ARROW_HEIGHT }), static_cast<Direction>(i));
	}
	view_chart_start(&Source);
}

/* What the HUD's plane shows, and the parts that changed go to it. */
alignas(4) uint8_t HudDots[UI_WIDTH * UI_HUD_H];
static_assert(UI_HUD_H == VIEW_HUD_HEIGHT && UI_TABS_H == VIEW_TABS_HEIGHT);
static_assert(UI_ORB_WIDTH == VIEW_ORB_WIDTH && UI_ORB_HEIGHT == VIEW_ORB_HEIGHT);

void PanelsDraw(bool all)
{
	platform_time_start();
	const uint32_t drawn = ui_draw(view_window_dots(), HudDots);
	const bool tabs = ui_tabs_shown();
	if (all) {
		uint32_t cells[UI_HUD_H / 8][3];
		std::memset(cells, 0xFF, sizeof(cells));
		view_hud_put(HudDots, cells);
	} else if ((drawn & UI_HUD) != 0) {
		view_hud_put(HudDots, ui_hud_cells);
	}
	if ((drawn & UI_TABS) != 0 && tabs) {
		uint8_t *const dots = static_cast<uint8_t *>(std::malloc(UI_WIDTH * UI_TABS_H));
		if (dots != nullptr) {
			ui_tabs_draw(dots);
			view_tabs_put(dots, ui_tabs_cells);
			std::free(dots);
		}
	}
	if (all)
		ui_orbs_lost();
	const bool orbs = ui_orbs_shown();
	if (orbs)
		ui_orbs_draw(view_orb_dots(0), view_orb_dots(1));
	view_over_set(tabs, !orbs ? VIEW_HUD_PLANE : ui_orbs_alone() ? VIEW_HUD_ORBS_ALONE : VIEW_HUD_ORBS);
	view_window_set(ui_window_box.x, ui_window_box.y, ui_window_box.w, ui_window_box.h);
	const uint32_t us = platform_time_us();
	if (us > PanelsLong)
		platform_say("  panels: %lu us\n", static_cast<unsigned long>(us));
}
#endif

/* The folder's name in capitals is the file's. */
void FileName(char *to, const char *path)
{
	size_t i = 0;
	for (; path[i] != '\\' && path[i] != '/' && path[i] != '\0'; i++)
		to[i] = static_cast<char>(std::toupper(path[i]));
	std::strcpy(to + i, ".ART");
}

/* The light's tables after a kind's own colours; InitMonsterTRN's rule for 255. */
const uint8_t *TableMake(const std::string &file)
{
	if (file.empty())
		return view_lights();

	char path[64];
	uint8_t colours[VIEW_COLOURS];
	std::snprintf(path, sizeof(path), "monsters\\%s.trn", file.c_str());
	LoadFileInMem(path, colours, sizeof(colours));

	uint8_t *table = static_cast<uint8_t *>(std::malloc(VIEW_LEVELS * VIEW_COLOURS));
	for (int level = 0; level < VIEW_LEVELS; level++)
		for (int i = 0; i < VIEW_COLOURS; i++)
			table[level * VIEW_COLOURS + i] = view_lights()[level * VIEW_COLOURS + (colours[i] == 255 ? 0 : colours[i])];
	return table;
}

/* The cartridge after the game's own data: files one after the other, and one that is already where it has to be isn't read again. */
struct Loaded {
	char name[16];
	const uint8_t *place, *end;
} Files[32];
unsigned FileCount, FileAt;
uint8_t *Place;
uint32_t Read;

const uint8_t *FileGet(const char *name, uint32_t room = 0)
{
	const uint8_t *const place = Place;

	if (FileAt < FileCount && std::strcmp(Files[FileAt].name, name) == 0 && Files[FileAt].place == place) {
		Place = const_cast<uint8_t *>(Files[FileAt++].end);
		return place;
	}

	cdfs_path_entry_t entry;
	if (cdfs_path_find(name, &entry) != 0 || FileAt == std::size(Files) || Place + entry.size + 2047 > platform_room_end()) {
		platform_say("%s: not on the disc, or no room\n", name);
		platform_stop();
	}
	Read += entry.size;
	Place = art_read(name, Place);
	if (room != 0)
		Place = const_cast<uint8_t *>(place) + room;
	Loaded &file = Files[FileAt++];
	std::snprintf(file.name, sizeof(file.name), "%s", name);
	file.place = place;
	file.end = Place;
	FileCount = FileAt;
	/* A dungeon fills the room; the town's bar takes its last step with the level. */
	view_cut_bar(static_cast<uint32_t>(Place - platform_room()), static_cast<uint32_t>(platform_room_end() - platform_room()));
	return place;
}

/* The last file read, cut to the bytes that this level uses: it isn't the whole file for the next one. */
void FileCut(uint32_t bytes)
{
	Loaded &file = Files[FileAt - 1];

	Place = const_cast<uint8_t *>(file.place) + ((bytes + 2047) & ~2047u);
	file.name[0] = '\0';
	file.end = Place;
}

/* The objects are all made with the level; the ones that come out of another are of a kind that is there. */
bool ObjectWanted(const char *name)
{
	for (int i = 0; i < ActiveObjectCount; i++)
		if (std::strncmp(ObjMasterLoadList[AllObjects[Objects[ActiveObjects[i]]._otype].ofindex].c_str(), name, 8) == 0)
			return true;
	return false;
}

void ArtFree(art_t *art)
{
	std::free(art->dots);
	std::free(art->runs);
	std::memset(art, 0, sizeof(*art));
}

/* The hero's pictures with what it holds now, over the ones with what it held. */
void HeroOpen()
{
	static const char *const town[] = { "st", "wl" };
	const bool inTown = leveltype == DTYPE_TOWN;

	art_open(&HeroArt, HeroFile);
	for (size_t i = 0; i < std::size(HeroNames); i++)
		HeroAnimations[i] = art_animation_find(&HeroArt, inTown ? town[i == HeroWalk ? 1 : 0] : HeroNames[i]);
}

void HeroName(char *to, size_t size)
{
	HeroLook = MyPlayer->_pgfxnum & 0xF;
	std::snprintf(to, size, "%s_%c.ART", leveltype == DTYPE_TOWN ? "TOWN" : "HERO", std::toupper(HeroLooks[HeroLook]));
}

/* A sword that is taken or dropped is another file: it goes in the same place, and the game waits for the disc. */
void HeroLookCheck()
{
	if ((MyPlayer->_pgfxnum & 0xF) == HeroLook)
		return;
	/* Dying takes what it holds, and every file has the same death: a read then stopped the game for 1.5 s at the last blow. */
	if (MyPlayer->hasNoLife())
		return;

	char name[16];
	HeroName(name, sizeof(name));
	ArtFree(&HeroArt);
#ifdef LOGIC_PLAY
	sound_disc_take();
#endif
	(void)art_read(name, const_cast<uint8_t *>(HeroFile));
#ifdef LOGIC_PLAY
	sound_disc_give();
#endif
	for (Loaded &file : Files)
		if (file.place == HeroFile)
			std::snprintf(file.name, sizeof(file.name), "%s", name);
	HeroOpen();
	view_pictures_drop(0);
}

} // namespace
} // namespace devilution

using namespace devilution;

void logic_kinds_ready(void)
{
	std::free(Sheets);
	KindCount = static_cast<unsigned>(LevelMonsterTypeCount);
	Sheets = static_cast<Sheet(*)[Graphics]>(std::calloc(KindCount, sizeof(*Sheets)));
	for (unsigned kind = 0; kind < KindCount; kind++) {
		for (int graphic = 0; graphic < Graphics; graphic++) {
			Sheet &sheet = Sheets[kind][graphic];
			for (int i = 0; i < Directions; i++)
				sheet.places[i] = __builtin_bswap32(static_cast<uint32_t>(offsetof(Sheet, lists) + i));
			if (LevelMonsterTypes[kind].data().hasAnim(graphic))
				LevelMonsterTypes[kind].anims[graphic].sprites = ClxSpriteListOrSheet { reinterpret_cast<const uint8_t *>(&sheet), Directions };
		}
	}
}

/* The loading's picture is read where the last monsters were, before what the levels are kept with. */
static void CutShow(int cut)
{
	uint8_t *const place = platform_room_end() - PLATFORM_SCRATCH - PLATFORM_CUT_ROOM;
	char name[16];

	std::snprintf(name, sizeof(name), "CUT%d.BIN", cut);
	(void)art_read(name, place);
	view_cut(place);
	while (FileCount != 0 && Files[FileCount - 1].end > place)
		FileCount--;
}

static void LevelLeave()
{
	/* The town's maps, if they are there, are under what is read next. */
	platform_data_away_drop();
	if (!Drawn)
		return;
	Drawn = false;
	if (Open)
		view_frame_end();
	Open = false;
	view_stop();
	for (unsigned kind = 0; kind < KindCount; kind++) {
		/* Kinds of one folder have one art, and the last of them frees it: ArtFree clears its own kind's, so the ones before no longer
		 * say what they had. Looking back at those freed it twice, and the next level's load ran over the heap. */
		bool shared = false;
		for (unsigned i = kind + 1; i < KindCount; i++)
			shared = shared || Kinds[i].art.dots == Kinds[kind].art.dots;
		if (Kinds[kind].table != view_lights())
			std::free(const_cast<uint8_t *>(Kinds[kind].table));
		if (!shared)
			ArtFree(&Kinds[kind].art);
	}
	std::free(Kinds);
	Kinds = nullptr;
	KindCount = 0;
	std::free(Uniques);
	Uniques = nullptr;
	UniqueCount = 0;
	std::free(ObjectAnimations);
	ObjectAnimations = nullptr;
	ArtFree(&HeroArt);
	ArtFree(&ObjectArt);
	ArtFree(&TownerArt);
	ArtFree(&ItemArt);
	ArtFree(&MissileArts[0]);
	ArtFree(&MissileArts[1]);
	/* The levels are kept and brought back by way of the cartridge's last bytes. */
	while (FileCount != 0 && Files[FileCount - 1].end > platform_room_end() - PLATFORM_SCRATCH)
		FileCount--;
}

void logic_level_leave(int cut)
{
	LevelLeave();
	CutShow(cut);
}

void logic_level_ready(void)
{
	const bool town = leveltype == DTYPE_TOWN;
	const uint8_t *files[KindsMost];
	const uint8_t *objects = nullptr, *towners = nullptr;
	unsigned folders = 0;
	char name[16];

	Place = platform_room();
	FileAt = 0;
	Read = 0;
#ifdef LOGIC_PLAY
	const uint8_t *const items = FileGet("ITEMS.ART");
	const uint8_t *const missiles = FileGet("MISSILE1.ART");
	HeroName(name, sizeof(name));
#else
	std::strcpy(name, "HERO.ART");
#endif
	HeroFile = FileGet(name, town ? 0 : HeroRoom);
	if (town) {
		towners = FileGet("TOWNERS.ART");
	} else {
		objects = FileGet("OBJECTS.ART");
		FileCut(art_keep(const_cast<uint8_t *>(objects), ObjectWanted));
	}

	/* What is left of low work RAM, less what is asked for below and what the game may still ask for. */
	uint32_t monsters = 0;	/* the bytes of their files */
	for (unsigned kind = 0; kind < KindCount; kind++) {
		bool shared = LevelMonsterTypes[kind].type == MT_GOLEM;
		for (unsigned i = 0; i < kind; i++)
			shared = shared || std::strcmp(LevelMonsterTypes[i].data().spritePath(), LevelMonsterTypes[kind].data().spritePath()) == 0;
		if (shared)
			continue;
		folders++;
		char file[16];
		cdfs_path_entry_t found;
		FileName(file, LevelMonsterTypes[kind].data().spritePath());
		monsters += cdfs_path_find(file, &found) == 0 ? (found.size + 2047) & ~2047u : 0;
	}
	const uint32_t left = platform_heap_left(),
	    other = 0x18000 + KindCount * VIEW_LEVELS * VIEW_COLOURS + (folders + 5) * ArtTables + (town ? 0x20000 : 0x14000);
	uint32_t blocksRoom = left > other ? left - other : 0;
	/* A level whose monsters might not fit after its tiles sends that much more of the tiles to low work RAM, out of what the game had
	 * spare: of 100,000 seeds, 3 of the second level needed it. */
	const int32_t over = static_cast<int32_t>(Place - platform_data() + TilesKeptMost + monsters + 2047 - (platform_room_end() - platform_data()));
	if (!town && over > 0 && left > LeftLeast)
		blocksRoom = std::max(blocksRoom, std::min<uint32_t>(over + 4096, left - LeftLeast));
	const view_map_t map = { &dPiece[0][0], &dLight[0][0], &dSpecial[0][0], &dTransVal[0][0], TransList.data(),
		reinterpret_cast<const uint8_t *>(SOLData), static_cast<uint8_t>(TileProperties::Transparent), town, blocksRoom,
		DoorPieces, DoorPiecesEnd };
	uint8_t *const tiles = const_cast<uint8_t *>(FileGet(town ? "TOWN.TIL" : "L1.TIL"));
	/* The tiles that are kept are those of the pieces in the map, and a level come back to, or taken up again, may have doors open: what
	 * such a door shows closed isn't in the map then, and it wasn't drawn when it was closed (tests/sweep: pieces 44 and 45). The doors are
	 * closed in the map while the tiles are chosen; what they show open is in DoorPieces. */
	std::array<uint16_t *, 2 * MAXOBJECTS> changed;
	std::array<uint16_t, 2 * MAXOBJECTS> was;
	unsigned changes = 0;
	for (int i = 0; !town && i < ActiveObjectCount; i++) {
		const Object &door = Objects[ActiveObjects[i]];
		if (door._otype != OBJ_L1LDOOR && door._otype != OBJ_L1RDOOR)
			continue;
		const Point beside = door.position + (door._otype == OBJ_L1LDOOR ? Direction::NorthEast : Direction::NorthWest);
		for (const auto &[at, closed] : { std::pair { door.position, door._oVar1 }, std::pair { beside, door._oVar2 } }) {
			changed[changes] = &dPiece[at.x][at.y];
			was[changes++] = dPiece[at.x][at.y];
			dPiece[at.x][at.y] = closed - 1;
		}
	}
	const uint32_t kept = view_tiles_open(tiles, &map);
	while (changes != 0) {
		changes--;
		*changed[changes] = was[changes];
	}
	FileCut(kept);
	/* What tools/room.py works the same out from. */
	platform_say("room: left %lu other %lu moved %lu at most, tiles %lu\n", static_cast<unsigned long>(left), static_cast<unsigned long>(other),
	    static_cast<unsigned long>(blocksRoom), static_cast<unsigned long>(kept));

	/* The colours and the panel are only copied from: the monsters go over them. */
#ifdef LOGIC_PLAY
	std::snprintf(name, sizeof(name), "SCREEN%d.BIN", town ? 0 : (currlevel - 1) % 5 + 1);
#else
	std::strcpy(name, "SCREEN.BIN");
#endif
	(void)art_read(name, Place);
	view_start(Place);
	Drawn = true;

	Kinds = static_cast<Kind *>(std::calloc(KindCount, sizeof(Kind)));
	for (unsigned kind = 0; kind < KindCount; kind++) {
		files[kind] = nullptr;
		/* The golem comes only by its spell. */
		if (LevelMonsterTypes[kind].type == MT_GOLEM)
			continue;
		for (unsigned i = 0; i < kind; i++)
			if (files[i] != nullptr && std::strcmp(LevelMonsterTypes[i].data().spritePath(), LevelMonsterTypes[kind].data().spritePath()) == 0) {
				files[kind] = files[i];
				Kinds[kind].art = Kinds[i].art;
			}
		if (files[kind] == nullptr) {
			char file[16];
			FileName(file, LevelMonsterTypes[kind].data().spritePath());
			files[kind] = FileGet(file);
			art_open(&Kinds[kind].art, files[kind]);
		}
	}

#ifdef LOGIC_PLAY
	const uint8_t *others = nullptr;
	cdfs_path_entry_t entry;
	if (cdfs_path_find("MISSILE2.ART", &entry) == 0 && Place + entry.size + 2047 < platform_room_end())
		others = FileGet("MISSILE2.ART");
#endif
	platform_say("the cartridge: %lu bytes, %lu read\n", static_cast<unsigned long>(Place - platform_data()), static_cast<unsigned long>(Read));

	HeroOpen();
#ifdef LOGIC_PLAY
	art_open(&ItemArt, items);
	for (int i = 0; i < ItemKinds; i++)
		ItemAnimations[i] = art_animation_find(&ItemArt, ItemNames[i]);
	art_open(&MissileArts[0], missiles);
	if (others != nullptr)
		art_open(&MissileArts[1], others);
	for (int i = 0; i < MissileKinds; i++) {
		MissileAnimations[i] = {};
		if (i > static_cast<int>(MissileGraphicID::BloodStarRedExplosion) || GetMissileSpriteData(static_cast<MissileGraphicID>(i)).name.empty())
			continue;
		std::snprintf(name, sizeof(name), "%s", GetMissileSpriteData(static_cast<MissileGraphicID>(i)).name.c_str());
		for (const art_t &art : MissileArts)
			if (MissileAnimations[i].animation == nullptr && art.file != nullptr)
				MissileAnimations[i] = { &art, art_animation_find(&art, name) };
	}
#endif
	if (town) {
		art_open(&TownerArt, towners);
		TownersFind();
	} else {
		art_open(&ObjectArt, objects);
		ObjectAnimations = static_cast<const art_animation_t **>(std::calloc(ObjMasterLoadList.size(), sizeof(*ObjectAnimations)));
		for (size_t i = 0; i < ObjMasterLoadList.size(); i++) {
			std::snprintf(name, sizeof(name), "%s", ObjMasterLoadList[i].c_str());
			ObjectAnimations[i] = art_animation_find(&ObjectArt, name);
		}
	}

	for (unsigned kind = 0; kind < KindCount; kind++) {
		static const char *const names[Graphics] = { "n", "w", "a", "h", "d", "s" };
		if (files[kind] == nullptr)
			continue;
		Kinds[kind].table = TableMake(LevelMonsterTypes[kind].data().trnFile);
		for (int graphic = 0; graphic < Graphics; graphic++)
			Kinds[kind].animations[graphic] = art_animation_find(&Kinds[kind].art, names[graphic]);
	}
	platform_say("the art is in, heap %lu, %lu left\n", static_cast<unsigned long>(platform_heap()), static_cast<unsigned long>(platform_heap_left()));
}

void logic_scene_start(void)
{
	view_cut_bar(1, 1);
	view_cut_end();
#ifdef DIABLO_UI
	ui_window_lost();
	PanelsDraw(true);
	ChartStart();
#endif
	/* The first frame draws the whole ring; the second is as any other. */
	CorpsesFind();
	Ticks = 0;
	Started = view_fields;
	for (int i = 0; i < 2; i++) {
		FrameStart();
		view_frame_end();
	}
	std::memset(&view_figures, 0, sizeof(view_figures));
	Together = Lost = 0;
	Started = SceneField = ShownField = view_shown_get();
}

#if defined(LOGIC_PLAY) && !defined(LOGIC_QUIET)
/* Every 100 ticks, 5 seconds: the frames there were and how many fields each took, 2 at the best. */
void FramesTell()
{
	const view_figures_t &f = view_figures;

	if (Ticks % 100 != 0)
		return;
	platform_say("  %lu frames; in 2 fields %lu, 3 %lu, 4 %lu, more %lu; no room %lu, units %lu, lost %lu\n", static_cast<unsigned long>(f.frames),
	    static_cast<unsigned long>(f.fields[2]), static_cast<unsigned long>(f.fields[3]), static_cast<unsigned long>(f.fields[4]),
	    static_cast<unsigned long>(f.fields[5] + f.fields[6] + f.fields[7]), static_cast<unsigned long>(f.no_room), static_cast<unsigned long>(f.units_worst),
	    static_cast<unsigned long>(Lost));
	std::memset(&view_figures, 0, sizeof(view_figures));
	Lost = 0;
}
#endif

/* The ticks go by the clock and the frames by what is left. While the slave makes a frame's pictures, the ticks that the next one needs
 * run here. A frame that takes longer has more than one tick before it; past three the game slows down rather than stop its picture. */
void logic_wait(void)
{
	while (true) {
		const uint32_t passed = ShownField + (Open ? FieldsFrame : 0) - Started, due = passed / FieldsTick + 1;

		if (due > Ticks && Together < TicksTogether) {
			Together++;
			Ticks++;
#if defined(LOGIC_PLAY) && !defined(LOGIC_QUIET)
			FramesTell();
#endif
			return;
		}
		if (due > Ticks) {
			Started += (due - Ticks) * FieldsTick;
			Lost += (due - Ticks) * FieldsTick;
		}
		if (Open) {
			if (Together != 0)
				view_map_changed();
			Told = Together;
			view_frame_end();
			ShownField = view_shown_get();
			Open = false;
			continue;
		}
		if (Together != 0) {
#ifdef LOGIC_PLAY
			HeroLookCheck();
#endif
			CorpsesFind();
			if (Together != Told)
				view_map_changed();
		}
		Together = Told = 0;
#ifdef DIABLO_UI
		PanelsDraw(false);
#endif
		FrameStart();
		Open = true;
	}
}

void logic_scene_end(void)
{
	static const char *const names[VIEW_FIGURES] = { "ring", "light", "pictures", "wait", "things", "decode", "cut", "load" };
	if (Open)
		view_frame_end();
	Open = false;

	const view_figures_t &f = view_figures;
	const uint32_t fields = view_fields - SceneField, frames = std::max<uint32_t>(f.frames, 1);
	char text[64];

	platform_say("picture: %lu frames in %lu fields, %lu.%lu a second, %lu fields lost\n", static_cast<unsigned long>(f.frames), static_cast<unsigned long>(fields),
	    static_cast<unsigned long>(f.frames * 60 / fields), static_cast<unsigned long>(f.frames * 600 / fields % 10), static_cast<unsigned long>(Lost));
	platform_say("  frames by fields:");
	for (const uint32_t count : f.fields)
		platform_say(" %lu", static_cast<unsigned long>(count));
	platform_say("\n  things: mean %lu, worst %lu; pictures: mean %lu.%lu, worst %lu, %lu dots each\n", static_cast<unsigned long>(f.things / frames),
	    static_cast<unsigned long>(f.things_worst), static_cast<unsigned long>(f.pictures / frames), static_cast<unsigned long>(f.pictures * 10 / frames % 10),
	    static_cast<unsigned long>(f.pictures_worst), static_cast<unsigned long>(f.pictures != 0 ? f.dots / f.pictures : 0));
	platform_say("  no room %lu, units %lu, parts %lu, late %lu, lights %lu\n", static_cast<unsigned long>(f.no_room), static_cast<unsigned long>(f.units_worst),
	    static_cast<unsigned long>(f.parts), static_cast<unsigned long>(f.parts_late), static_cast<unsigned long>(f.names));
	for (int i = 0; i < VIEW_FIGURES; i++)
		platform_say("  %s: %lu times, mean %lu us, worst %lu us\n", names[i], static_cast<unsigned long>(f.times[i].count),
		    static_cast<unsigned long>(f.times[i].count != 0 ? f.times[i].sum / f.times[i].count : 0), static_cast<unsigned long>(f.times[i].worst));
	std::snprintf(text, sizeof(text), "%2lu.%lu frames a second, %2lu things", static_cast<unsigned long>(f.frames * 60 / fields),
	    static_cast<unsigned long>(f.frames * 600 / fields % 10), static_cast<unsigned long>(f.things / frames));
	view_text(23, 3, text);
}
