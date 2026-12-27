**Sound**

- `PlaySFX` (877, 4290, 4293, 4295, 4297, 4299, 4303): plays a sound effect; result not needed
- `stream_stop` (921, 935): stops audio stream; result not needed
- `effect_is_playing` (920, 935, 2618, 2654, 2806, 2998): checks if a sound is playing; result needed
- `PlayInGameMovie` (2897): plays a video; result not needed
- `sound_get_or_set_music_volume` (4117, 4118, 4126): gets/sets music volume; return value needed (4117)
- `music_start` (4120): starts music; result not needed
- `music_stop` (4090, 4124): stops music; result not needed
- `snd_play_snd` (4586): plays a loaded sound at position; result not needed
- `SoundFileLoadWithStatus` (3545): loads a sound file; result needed
- `gbSndInited` (3524, 4572): flag for sound system init; value needed
- `gbSoundOn` (118, 882, 4132, 4572): flag for sound enabled; value needed

**Network messages**

- `NetSendCmdQuest` (881, 924, 1447, 1457, 1462, 2599, 2605, 2609, 2657, 2801, 2811, 2900, 2910, 2976, 2980, 4768, 4780, 4795, 4803, 4811): sends quest update; result not needed
- `NetSendCmdParam1` (1150): sends parameter command; result not needed
- `NetSendCmdLocParam1` (3883, 3888, 4052, 4853): sends location+param command; result not needed
- `NetSendCmdMonDmg` (3888): sends monster damage; result not needed
- `NetSendCmdSpawnMonster` (3809, 4853): sends spawn monster command; result not needed
- `SNetLeaveGame` (4087): sends leave-game message; result not needed

**File I/O**

- `LoadFileInMem` (177): loads file into memory; result needed
- `LoadFileInMem<uint16_t>` (548, 552, 556, 560, 564, 581): loads DUN file; result needed
- `LoadFileInMemWithStatus<uint16_t>` (616, 620, 624, 628): loads DUN file with status; result needed
- `LoadFileInMemWithStatus<uint8_t>` (3325): loads TRN file; result needed
- `MultiFileLoader` (3219): loads multiple CL2 sprite files; result needed

**SDL**

- `SDL_Delay` (4093): sleeps; result not needed

**Text formatting (fmt)**

- `StrCat` (1450, 3081, 4882): formats a string; result needed
- `FormatRuntime` (4482, 4484, 4510, 4545): formats a string for display; result needed
- `LogVerbose` (3650, 3655): logs a formatted message; result not needed

**Lua**

- `lua::OnMonsterTakeDamage` (3875): Lua event callback; result not needed

**Drawing / UI / Rendering**

- `RedrawComponent` (3915, 3925): marks a panel component for redraw; result not needed
- `AddInfoBoxString` (4482, 4484, 4510, 4515, 4518, 4526, 4529, 4535, 4545, 4550, 4551, 4553, 4555, 4557, 4559): adds a string to the info box; result not needed
- `play_movie` (4102, 4105, 4109, 4112, 4122): plays a movie file; result not needed
- `ClxApplyTrans` (188, 190): applies color translation to sprites; result not needed
- `Cl2ToClx` (3235): converts CL2 to CLX format; result not needed
- `GetOptions` (4481, 4586): reads game options; result needed

**Localization**

- `_()` (3074, 3076, 3078, 4482, 4484, 4510, 4515, 4518, 4520, 4522, 4524, 4528, 4530, 4532, 4534, 4545, 4550, 4551, 4553, 4555, 4557, 4559): translates a string; result needed

**Game-logic-adjacent but external subsystems**

- `CalculateSoundPosition` (4583): computes volume/pan from position; result needed (return value)
- `app_fatal` (1450, 3081): fatal error; result not needed
- `GetLCGEngineState` (3806, 4849): gets RNG state for network sync; result needed
- `SetRndSeed` (3814, 3826, 4013, 4275, 4791): sets RNG seed; result not needed
- `AdvanceRndSeed` (227, 228, 4276): advances RNG; result needed
- `GenerateRnd` (205, 206, 304, 323, etc.): random number; result needed
- `FlipCoin` (1740, 1741, etc.): random bool; result needed