/**
 *    Name:         sdl_shim.h
 *    Description:  The part of SDL 3's names DevilutionX's logic asks for, without SDL: there is no window, no event and no thread.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#define SDL_VERSION_ATLEAST(a, b, c) 1
#define SDL_BIG_ENDIAN 4321
#define SDL_LIL_ENDIAN 1234
#if __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
#define SDL_BYTEORDER SDL_BIG_ENDIAN
#else
#define SDL_BYTEORDER SDL_LIL_ENDIAN
#endif

typedef uint8_t Uint8;
typedef uint16_t Uint16;
typedef uint32_t Uint32;
typedef uint64_t Uint64;
typedef int8_t Sint8;
typedef int16_t Sint16;
typedef int32_t Sint32;
typedef int64_t Sint64;

typedef uint32_t SDL_Keycode;
typedef int SDL_Scancode;
typedef uint16_t SDL_Keymod;
typedef uint32_t SDL_JoystickID;
typedef uint64_t SDL_ThreadID;
typedef uint32_t SDL_WindowID;
typedef uint64_t SDL_FingerID;
typedef uint64_t SDL_TouchID;
typedef int SDL_GamepadButton;
typedef int SDL_GamepadAxis;
typedef int SDL_GamepadType;
typedef int SDL_PixelFormat;
typedef int SDL_BlendMode;
typedef int SDL_ScaleMode;
typedef int SDL_TextureAccess;
typedef uint32_t SDL_AudioDeviceID;
#define SDLCALL
#define SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK 0xFFFFFFFFu
#define SDL_arraysize(a) (sizeof(a) / sizeof((a)[0]))
#define SDL_ALPHA_OPAQUE 255
#define SDL_ALPHA_TRANSPARENT 0
#define SDL_TOUCH_MOUSEID 0xFFFFFFFFu

struct SDL_Rect { int x, y, w, h; };
struct SDL_FRect { float x, y, w, h; };
struct SDL_Point { int x, y; };
struct SDL_Color { Uint8 r, g, b, a; };
struct SDL_Palette { int ncolors; SDL_Color *colors; Uint32 version; int refcount; };
struct SDL_PixelFormatDetails { SDL_PixelFormat format; Uint8 bits_per_pixel, bytes_per_pixel; };
struct SDL_Surface { Uint32 flags; SDL_PixelFormat format; int w, h, pitch; void *pixels; int refcount; void *reserved; };
struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;
struct SDL_Cursor;
struct SDL_Mutex;
struct SDL_Thread;
struct SDL_Gamepad;
struct SDL_Joystick;
struct SDL_IOStream;

struct SDL_CommonEvent { Uint32 type; Uint64 timestamp; };
struct SDL_KeyboardEvent { Uint32 type; SDL_WindowID windowID; SDL_Scancode scancode; SDL_Keycode key; SDL_Keymod mod; bool down, repeat; };
struct SDL_TextInputEvent { Uint32 type; const char *text; };
struct SDL_TextEditingEvent { Uint32 type; const char *text; Sint32 start, length; };
struct SDL_MouseMotionEvent { Uint32 type; Uint32 which; float x, y, xrel, yrel; };
struct SDL_MouseButtonEvent { Uint32 type; Uint32 which; Uint8 button; bool down; Uint8 clicks; float x, y; };
struct SDL_MouseWheelEvent { Uint32 type; Uint32 which; float x, y; int direction; Sint32 integer_x, integer_y; };
struct SDL_GamepadAxisEvent { Uint32 type; SDL_JoystickID which; Uint8 axis; Sint16 value; };
struct SDL_GamepadButtonEvent { Uint32 type; SDL_JoystickID which; Uint8 button; bool down; };
struct SDL_GamepadDeviceEvent { Uint32 type; SDL_JoystickID which; };
struct SDL_JoyAxisEvent { Uint32 type; SDL_JoystickID which; Uint8 axis; Sint16 value; };
struct SDL_JoyBallEvent { Uint32 type; SDL_JoystickID which; Uint8 ball; Sint16 xrel, yrel; };
struct SDL_JoyHatEvent { Uint32 type; SDL_JoystickID which; Uint8 hat; Uint8 value; };
struct SDL_JoyButtonEvent { Uint32 type; SDL_JoystickID which; Uint8 button; bool down; };
struct SDL_JoyDeviceEvent { Uint32 type; SDL_JoystickID which; };
struct SDL_TouchFingerEvent { Uint32 type; SDL_TouchID touchID; SDL_FingerID fingerID; float x, y, dx, dy, pressure; };
struct SDL_WindowEvent { Uint32 type; SDL_WindowID windowID; Sint32 data1, data2; };
struct SDL_AudioDeviceEvent { Uint32 type; SDL_AudioDeviceID which; bool recording; };
struct SDL_DisplayMode { SDL_PixelFormat format; int w, h; float pixel_density, refresh_rate; };
struct SDL_UserEvent { Uint32 type; Sint32 code; void *data1, *data2; };
union SDL_Event {
	Uint32 type;
	SDL_CommonEvent common;
	SDL_KeyboardEvent key;
	SDL_TextInputEvent text;
	SDL_TextEditingEvent edit;
	SDL_MouseMotionEvent motion;
	SDL_MouseButtonEvent button;
	SDL_MouseWheelEvent wheel;
	SDL_GamepadAxisEvent gaxis;
	SDL_GamepadButtonEvent gbutton;
	SDL_GamepadDeviceEvent gdevice;
	SDL_JoyAxisEvent jaxis;
	SDL_JoyBallEvent jball;
	SDL_JoyHatEvent jhat;
	SDL_JoyButtonEvent jbutton;
	SDL_JoyDeviceEvent jdevice;
	SDL_TouchFingerEvent tfinger;
	SDL_WindowEvent window;
	SDL_UserEvent user;
	SDL_AudioDeviceEvent adevice;
};

/* Events and keys: only told apart, never sent. */
#include "sdl_names.h"

enum { SDL_LOG_CATEGORY_APPLICATION, SDL_LOG_CATEGORY_ERROR, SDL_LOG_CATEGORY_ASSERT, SDL_LOG_CATEGORY_SYSTEM, SDL_LOG_CATEGORY_AUDIO,
	SDL_LOG_CATEGORY_VIDEO, SDL_LOG_CATEGORY_RENDER, SDL_LOG_CATEGORY_INPUT, SDL_LOG_CATEGORY_TEST };
enum SDL_LogPriority { SDL_LOG_PRIORITY_INVALID, SDL_LOG_PRIORITY_TRACE, SDL_LOG_PRIORITY_VERBOSE, SDL_LOG_PRIORITY_DEBUG, SDL_LOG_PRIORITY_INFO,
	SDL_LOG_PRIORITY_WARN, SDL_LOG_PRIORITY_ERROR, SDL_LOG_PRIORITY_CRITICAL, SDL_LOG_PRIORITY_COUNT };
enum SDL_IOWhence { SDL_IO_SEEK_SET, SDL_IO_SEEK_CUR, SDL_IO_SEEK_END };

inline void SDL_Log(const char *, ...) {}
inline void SDL_LogVerbose(int, const char *, ...) {}
inline void SDL_LogDebug(int, const char *, ...) {}
inline void SDL_LogInfo(int, const char *, ...) {}
inline void SDL_LogWarn(int, const char *, ...) {}
inline void SDL_LogError(int, const char *, ...) {}
inline void SDL_LogCritical(int, const char *, ...) {}
inline void SDL_LogMessage(int, SDL_LogPriority, const char *, ...) {}
inline void SDL_LogMessageV(int, SDL_LogPriority, const char *, va_list) {}
inline SDL_LogPriority SDL_GetLogPriority(int) { return SDL_LOG_PRIORITY_CRITICAL; }

inline const char *SDL_GetError() { return ""; }
inline bool SDL_SetError(const char *, ...) { return false; }
inline bool SDL_ClearError() { return true; }
inline void SDL_free(void *p) { std::free(p); }
inline void *SDL_malloc(size_t n) { return std::malloc(n); }
/* The logic's clock, in milliseconds: logic/main.cpp moves it by a tick at a time. */
extern "C" Uint32 logic_ticks;
inline Uint64 SDL_GetTicks() { return logic_ticks; }
inline void SDL_Delay(Uint32) {}
/* The game sends itself only its own events, and one at a time: which level comes next. */
extern "C" int logic_event;
inline bool SDL_PushEvent(SDL_Event *event) { logic_event = event->user.code; return true; }
inline bool SDL_PollEvent(SDL_Event *) { return false; }
inline SDL_Keymod SDL_GetModState() { return 0; }
inline void SDL_SetModState(SDL_Keymod) {}
inline bool SDL_StartTextInput(SDL_Window *) { return true; }
inline bool SDL_StopTextInput(SDL_Window *) { return true; }
inline bool SDL_SetTextInputArea(SDL_Window *, const SDL_Rect *, int) { return true; }
inline bool SDL_ShowCursor() { return true; }
inline bool SDL_HideCursor() { return true; }
inline bool SDL_CursorVisible() { return false; }
inline Uint32 SDL_GetMouseState(float *x, float *y) { if (x) *x = 0; if (y) *y = 0; return 0; }
inline char *SDL_GetClipboardText() { return nullptr; }
inline bool SDL_SetClipboardText(const char *) { return true; }
inline bool SDL_HasClipboardText() { return false; }
inline bool SDL_ShowSimpleMessageBox(Uint32, const char *, const char *, SDL_Window *) { return true; }
inline bool SDL_PointInRect(const SDL_Point *p, const SDL_Rect *r)
{
	return p->x >= r->x && p->x < r->x + r->w && p->y >= r->y && p->y < r->y + r->h;
}
inline SDL_Surface *SDL_CreateSurface(int, int, SDL_PixelFormat) { return nullptr; }
inline SDL_Surface *SDL_CreateSurfaceFrom(int, int, SDL_PixelFormat, void *, int) { return nullptr; }
inline void SDL_DestroySurface(SDL_Surface *) {}
inline SDL_Palette *SDL_CreatePalette(int) { return nullptr; }
inline void SDL_DestroyPalette(SDL_Palette *) {}
inline bool SDL_SetPaletteColors(SDL_Palette *, const SDL_Color *, int, int) { return true; }
inline bool SDL_SetSurfacePalette(SDL_Surface *, SDL_Palette *) { return true; }
inline SDL_Palette *SDL_GetSurfacePalette(SDL_Surface *) { return nullptr; }
inline bool SDL_FillSurfaceRect(SDL_Surface *, const SDL_Rect *, Uint32) { return true; }
inline bool SDL_BlitSurface(SDL_Surface *, const SDL_Rect *, SDL_Surface *, const SDL_Rect *) { return true; }
inline bool SDL_LockSurface(SDL_Surface *) { return true; }
inline void SDL_UnlockSurface(SDL_Surface *) {}
inline bool SDL_SetSurfaceColorKey(SDL_Surface *, bool, Uint32) { return true; }
inline void SDL_DestroyWindow(SDL_Window *) {}
inline void SDL_DestroyRenderer(SDL_Renderer *) {}
inline void SDL_DestroyTexture(SDL_Texture *) {}
inline void SDL_DestroyCursor(SDL_Cursor *) {}
inline SDL_ThreadID SDL_GetCurrentThreadID() { return 0; }
typedef int (*SDL_ThreadFunction)(void *);
inline SDL_Thread *SDL_CreateThread(SDL_ThreadFunction, const char *, void *) { return nullptr; }
inline SDL_ThreadID SDL_GetThreadID(SDL_Thread *) { return 0; }
inline void SDL_WaitThread(SDL_Thread *, int *) {}
inline SDL_Mutex *SDL_CreateMutex() { static int one; return reinterpret_cast<SDL_Mutex *>(&one); }
inline void SDL_DestroyMutex(SDL_Mutex *) {}
inline void SDL_LockMutex(SDL_Mutex *) {}
inline void SDL_UnlockMutex(SDL_Mutex *) {}
inline bool SDL_CloseIO(SDL_IOStream *) { return true; }
inline size_t SDL_ReadIO(SDL_IOStream *, void *, size_t) { return 0; }
inline Sint64 SDL_SeekIO(SDL_IOStream *, Sint64, SDL_IOWhence) { return -1; }
inline Sint64 SDL_GetIOSize(SDL_IOStream *) { return 0; }

inline Uint16 SDL_Swap16(Uint16 v) { return __builtin_bswap16(v); }
inline Uint32 SDL_Swap32(Uint32 v) { return __builtin_bswap32(v); }
inline Uint64 SDL_Swap64(Uint64 v) { return __builtin_bswap64(v); }
#if SDL_BYTEORDER == SDL_BIG_ENDIAN
#define SDL_Swap16LE(v) SDL_Swap16(v)
#define SDL_Swap32LE(v) SDL_Swap32(v)
#define SDL_Swap64LE(v) SDL_Swap64(v)
#define SDL_Swap16BE(v) (v)
#define SDL_Swap32BE(v) (v)
#define SDL_Swap64BE(v) (v)
#else
#define SDL_Swap16LE(v) (v)
#define SDL_Swap32LE(v) (v)
#define SDL_Swap64LE(v) (v)
#define SDL_Swap16BE(v) SDL_Swap16(v)
#define SDL_Swap32BE(v) SDL_Swap32(v)
#define SDL_Swap64BE(v) SDL_Swap64(v)
#endif
#define SDL_MAX_UINT32 0xFFFFFFFFu
#define SDL_MAX_UINT8 0xFF
#define SDL_MAX_SINT16 0x7FFF
#define SDL_BITSPERPIXEL(f) 8
#define SDL_BYTESPERPIXEL(f) 1
inline SDL_Surface *SDL_ConvertSurface(SDL_Surface *, SDL_PixelFormat) { return nullptr; }
inline SDL_PixelFormat SDL_GetPixelFormatForMasks(int, Uint32, Uint32, Uint32, Uint32) { return 0; }
inline SDL_Texture *SDL_CreateTexture(SDL_Renderer *, SDL_PixelFormat, SDL_TextureAccess, int, int) { return nullptr; }
inline const bool *SDL_GetKeyboardState(int *) { static const bool keys[512] = {}; return keys; }
inline bool SDL_ConvertEventToRenderCoordinates(SDL_Renderer *, SDL_Event *) { return true; }
inline SDL_Keycode SDL_GetKeyFromScancode(SDL_Scancode, SDL_Keymod, bool) { return 0; }
inline SDL_Scancode SDL_GetScancodeFromKey(SDL_Keycode, SDL_Keymod *) { return 0; }
inline const char *SDL_GetKeyName(SDL_Keycode) { return ""; }
inline bool SDL_WarpMouseInWindow(SDL_Window *, float, float) { return true; }
inline Uint32 SDL_MapRGB(const SDL_PixelFormatDetails *, const SDL_Palette *, Uint8, Uint8, Uint8) { return 0; }
inline const SDL_PixelFormatDetails *SDL_GetPixelFormatDetails(SDL_PixelFormat) { return nullptr; }
inline char *SDL_GetBasePath() { return nullptr; }
inline char *SDL_GetPrefPath(const char *, const char *) { return nullptr; }
inline SDL_AudioDeviceID *SDL_GetAudioPlaybackDevices(int *count) { *count = 0; return nullptr; }
inline const char *SDL_GetAudioDeviceName(SDL_AudioDeviceID) { return ""; }
inline bool SDL_SetSurfaceClipRect(SDL_Surface *, const SDL_Rect *) { return true; }
typedef void (*SDL_LogOutputFunction)(void *, int, SDL_LogPriority, const char *);
inline void SDL_SetLogPriorities(SDL_LogPriority) {}
inline void SDL_SetLogPriority(int, SDL_LogPriority) {}
inline void SDL_SetLogOutputFunction(SDL_LogOutputFunction, void *) {}
inline Uint32 SDL_WasInit(Uint32) { return 0; }
inline void SDL_Quit() {}
inline SDL_Window *SDL_GetKeyboardFocus() { return nullptr; }
inline bool SDL_RenderCoordinatesToWindow(SDL_Renderer *, float x, float y, float *wx, float *wy) { *wx = x; *wy = y; return true; }
inline bool SDL_RenderCoordinatesFromWindow(SDL_Renderer *, float x, float y, float *rx, float *ry) { *rx = x; *ry = y; return true; }
inline bool SDL_DisableScreenSaver() { return true; }
inline Uint32 SDL_RegisterEvents(int) { return 0x8000; }
inline bool SDL_TryLockMutex(SDL_Mutex *) { return true; }
inline SDL_IOStream *SDL_IOFromFile(const char *, const char *) { return nullptr; }
typedef int SDL_EventType;
inline SDL_Surface *IMG_LoadPNG_IO(SDL_IOStream *) { return nullptr; }
