/**
 *    Name:         sounds.cpp
 *    Description:  DevilutionX's effects.cpp and engine/sound.cpp over game/sound.h, in place of its NOSOUND stubs. The game's random
 *                  numbers go as in the original, and nothing the game asks of a sound depends on whether it is heard (none plays, none
 *                  has a length): the PC, that has no sound here, makes the same sums.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <cctype>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include <magic_enum/magic_enum.hpp>

#include "effects.h"
#include "engine/random.hpp"
#include "engine/sound.h"
#include "engine/sound_position.hpp"
#include "player.h"

#include "sounds.h"

#ifdef LOGIC_PLAY
#include "../game/sound.h"
#else
/* The PC only plays the game back. */
#define sound_play(effect, volume, pan)				((void)(effect), (void)(volume), (void)(pan))
#define sound_monster(folder, kind, variant, volume, pan)	((void)(folder), (void)(kind), (void)(variant), (void)(volume), (void)(pan))
#define sound_level(folders, count)				((void)(folders), (void)(count))
#define sound_music(track)					((void)(track))
#define sound_playing(effect)					((void)(effect), false)
#define sound_tick()						((void)0)
#define sound_start()						((void)0)
#define sound_music_level(level)				((void)(level))
#define SOUND_FOLDERS						10
#endif

namespace devilution {

bool gbSndInited = true;
bool gbMusicOn = true;
bool gbSoundOn = true;
_music_id sgnMusicTrack = NUM_MUSIC;
int sfxdelay;
SfxID sfxdnum;

namespace {

/* The level's folders, in the order the level's kinds are made. A TSnd of a monster's is its place in them, its kind and its variant. */
char Folders[SOUND_FOLDERS][24];
unsigned FolderCount;
/* How loud, in quarters of what DevilutionX gives a sound, 64 to a dB: its own default is 0. */
int UserVolume = 0;

SfxID RndSFX(SfxID psfx)
{
	switch (psfx) {
	case SfxID::Warrior69:
	case SfxID::Sorceror69:
	case SfxID::Rogue69:
	case SfxID::Monk69:
	case SfxID::Swing:
	case SfxID::SpellAcid:
	case SfxID::OperateShrine:
		return static_cast<SfxID>(static_cast<int16_t>(psfx) + GenerateRnd(2));
	case SfxID::Warrior14:
	case SfxID::Warrior15:
	case SfxID::Warrior16:
	case SfxID::Warrior2:
	case SfxID::Rogue14:
	case SfxID::Sorceror14:
	case SfxID::Monk14:
		return static_cast<SfxID>(static_cast<int16_t>(psfx) + GenerateRnd(3));
	default:
		return psfx;
	}
}

void Play(SfxID id, bool located, Point position)
{
	int volume = 0;
	int pan = 0;

	if (located && !CalculateSoundPosition(position, &volume, &pan))
		return;
	/* The hero says a thing once at a time. */
	if (id >= SfxID::Warrior1 && id < SfxID::Monk1 && sound_playing(static_cast<unsigned>(id)))
		return;
	sound_play(static_cast<unsigned>(id), volume + (UserVolume * 4), pan);
}

} // namespace

bool effect_is_playing(SfxID nSFX) { return false; }
void stream_stop() { }

void PlaySFX(SfxID psfx)
{
	Play(RndSFX(psfx), false, { 0, 0 });
}

void PlaySfxLoc(SfxID psfx, Point position, bool randomizeByCategory)
{
	Play(randomizeByCategory ? RndSFX(psfx) : psfx, true, position);
}

void sound_stop() { }
void sound_update() { sound_tick(); }
void effects_cleanup_sfx(bool fullUnload) { }
void sound_init() { }
void ui_sound_init() { }
void effects_play_sound(SfxID id) { Play(id, false, { 0, 0 }); }
int GetSFXLength(SfxID nSFX) { return 0; }

std::expected<HeroSpeech, std::string> ParseHeroSpeech(std::string_view value)
{
	const std::optional<HeroSpeech> speech = magic_enum::enum_cast<HeroSpeech>(value);

	if (speech.has_value())
		return speech.value();
	return std::unexpected("Unknown enum value.");
}

void ClearDuplicateSounds() { }

void snd_play_snd(TSnd *pSnd, int lVolume, int lPan, int userVolume)
{
	if (pSnd == nullptr)
		return;
	sound_monster(pSnd->start_tc >> 8, (pSnd->start_tc >> 1) & 3, pSnd->start_tc & 1, lVolume + (UserVolume * 4), lPan);
}

/* Only InitMonsterSND asks for files: "monsters\<folder><a, h, d or s><1 or 2>.wav". */
std::unique_ptr<TSnd> sound_file_load(const char *path, bool stream)
{
	constexpr std::string_view Start = "monsters\\";
	constexpr std::string_view Kinds = "ahds";
	const std::string_view name = path;

	if (!name.starts_with(Start) || name.size() < Start.size() + 7)
		return nullptr;

	const std::string_view folder = name.substr(Start.size(), name.size() - Start.size() - 6);
	const size_t kind = Kinds.find(name[name.size() - 6]);
	const unsigned variant = name[name.size() - 5] == '2' ? 1 : 0;
	unsigned place = 0;

	if (kind == std::string_view::npos || folder.size() >= sizeof(Folders[0]))
		return nullptr;
	while (place < FolderCount && folder != Folders[place])
		place++;
	if (place == FolderCount) {
		if (FolderCount == SOUND_FOLDERS)
			return nullptr;
		memcpy(Folders[place], folder.data(), folder.size());
		Folders[place][folder.size()] = '\0';
		FolderCount++;
	}

	std::unique_ptr<TSnd> sound = std::make_unique<TSnd>();
	sound->start_tc = (place << 8) | (static_cast<unsigned>(kind) << 1) | variant;
	return sound;
}

std::expected<std::unique_ptr<TSnd>, std::string> SoundFileLoadWithStatus(const char *path, bool stream)
{
	return sound_file_load(path, stream);
}

TSnd::~TSnd() { }
void snd_init() { }
void snd_deinit() { }

_music_id GetLevelMusic(dungeon_type dungeonType)
{
	switch (dungeonType) {
	case DTYPE_TOWN:
		return TMUSIC_TOWN;
	default:
		/* The shareware ends in the cathedral. */
		return TMUSIC_CATHEDRAL;
	}
}

void music_stop()
{
	sound_music(-1);
	sgnMusicTrack = NUM_MUSIC;
}

void music_start(_music_id nTrack)
{
	sgnMusicTrack = nTrack;
	sound_music(nTrack);
}

void sound_disable_music(bool disable) { }
int sound_get_or_set_music_volume(int volume) { return 0; }
int sound_get_or_set_sound_volume(int volume) { return 0; }
int SoundGetOrSetAudioCuesVolume(int volume) { return 0; }
void music_mute() { }
void music_unmute() { }

void SoundsVolumes(int music, int effects)
{
	/* The driver takes it at once; the voices that sound go on as they are. */
	sound_music_level(static_cast<unsigned>(music));
	UserVolume = effects == 0 ? -1600 : (effects - SoundsVolumeMost) * 64;
}

void SoundsTry()
{
	sound_play(static_cast<unsigned>(SfxID::ItemGold), UserVolume * 4, 0);
}

void SoundsStart()
{
	sound_start();
}

void SoundsLevelLeave()
{
	FolderCount = 0;
}

void SoundsLevelReady()
{
	const char *folders[SOUND_FOLDERS];

	/* Every level has the golem, that comes only by a spell: its room is for the second variants of the ones that are there. */
	for (unsigned i = 0; i < FolderCount; i++)
		folders[i] = std::string_view(Folders[i]).starts_with("golem") ? nullptr : Folders[i];
	sound_level(folders, FolderCount);
	music_start(GetLevelMusic(leveltype));
}

} // namespace devilution
