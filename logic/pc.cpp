/**
 *    Name:         pc.cpp
 *    Description:  platform.h on a PC, the control: logic_pc <data block> [<tables' block> <the Saturn's text> <ticks>]. The last three are
 *                  for logic/play.cpp: its seed and its pad are taken out of what the disc said, and the sums must be the disc's. A text with a
 *                  seed and no pad is played by logic/bot.cpp.
 *    Version:      0.1.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

#include <execinfo.h>
#include <malloc.h>
#include <signal.h>
#include <unistd.h>

#include "language.h"
#include "choices.h"
#include "platform.h"

#ifdef PLAY_LEVEL
extern uint32_t bot_pad(uint32_t tick);
#endif

static std::vector<uint8_t> data, tables, scratch, store(1024 * 1024);
static std::vector<std::pair<uint32_t, uint32_t>> pads;	/* a tick and what is held from it on */
static uint32_t seed = 1, ticks;
static std::chrono::steady_clock::time_point started;

const uint8_t *platform_data() { return data.data(); }
/* The data file as it was, for the town's maps: the block is trimmed as on the Saturn, so that the same is read the same way here. */
static std::vector<uint8_t> whole;
const uint8_t *platform_data_away(uint32_t offset, uint32_t) { return whole.data() + offset; }
void platform_data_away_drop() { }
const uint8_t *platform_tables() { return tables.empty() ? nullptr : tables.data(); }
void platform_tables_done() { tables.clear(); }
uint32_t platform_seed() { return seed; }
bool platform_title(bool kept) { return kept; }
/* Only for whoever asks for it: a replay begins from its seed. */
platform_save_t platform_save_write(const char *which, const char *, const void *data, uint32_t size)
{
	const char *const name = strcmp(which, "DIABLO") == 0 ? getenv("SAVE") : nullptr;
	FILE *const file = name != nullptr ? fopen(name, "wb") : nullptr;
	if (file == nullptr)
		return PLATFORM_SAVE_NOWHERE;
	fwrite(data, 1, size, file);
	fclose(file);
	return PLATFORM_SAVE_OK;
}
platform_save_t platform_save_read(const char *which, void *data, uint32_t size)
{
	const char *const name = strcmp(which, "DIABLO") == 0 ? getenv("LOAD") : nullptr;
	FILE *const file = name != nullptr ? fopen(name, "rb") : nullptr;
	if (file == nullptr)
		return PLATFORM_SAVE_NOWHERE;
	const bool whole = fread(data, 1, size, file) == size;
	fclose(file);
	return whole ? PLATFORM_SAVE_OK : PLATFORM_SAVE_OTHER;
}
void platform_notice(const char *) { }
bool platform_spanish() { return getenv("SPANISH") != nullptr; }
/* A recorded game has the buttons as the logic got them. */
void platform_pad_map(const uint8_t *) { }
void platform_pad_plain(bool) { }
/* The games recorded before there were any had none of them, and their attack looked for its target. */
static unsigned helps_off = 0xFF & ~HELP_TARGET;
uint8_t platform_helps_off(uint8_t) { return static_cast<uint8_t>(helps_off); }
uint8_t *platform_scratch(uint32_t size)
{
	scratch.resize(size);
	return scratch.data();
}
uint8_t *platform_store(uint32_t *size)
{
	*size = static_cast<uint32_t>(store.size());
	return store.data();
}
uint32_t platform_pad(uint32_t tick)
{
	uint32_t held = 0;
	if (tick == ticks)
		_exit(0);
#ifdef PLAY_LEVEL
	if (pads.empty())
		return bot_pad(tick);
#endif
	for (const auto &[from, buttons] : pads)
		held = from <= tick ? buttons : held;
	return held;
}
void platform_say(const char *format, ...)
{
	va_list all;
	va_start(all, format);
	std::vprintf(format, all);
	va_end(all);
	std::fflush(stdout);
}
void platform_stop() { _exit(1); }
void platform_time_start() { started = std::chrono::steady_clock::now(); }
uint32_t platform_time_us() { return static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count()); }
uint32_t platform_heap() { return static_cast<uint32_t>(mallinfo2().uordblks); }

static void crashed(int)
{
	void *calls[30];
	backtrace_symbols_fd(calls, backtrace(calls, 30), 1);
	_exit(3);
}

static std::vector<uint8_t> file_get(const char *name)
{
	FILE *file = std::fopen(name, "rb");
	if (file == nullptr) {
		std::printf("no file: %s\n", name);
		std::exit(1);
	}
	std::fseek(file, 0, SEEK_END);
	std::vector<uint8_t> bytes(static_cast<size_t>(std::ftell(file)));
	std::rewind(file);
	if (std::fread(bytes.data(), bytes.size(), 1, file) != 1)
		std::exit(1);
	std::fclose(file);
	return bytes;
}

int main(int count, char **argv)
{
	signal(SIGSEGV, crashed);
	data = file_get(argv[1]);
	whole = data;
	data.resize(logic_data_trim(data.data(), static_cast<uint32_t>(data.size())));
	/* SPANISH=<SPANISH.BIN>: the game is in Spanish. */
	if (const char *const name = getenv("SPANISH")) {
		static const std::vector<uint8_t> texts = file_get(name);
		language_file(texts.data());
	}
	if (count > 4) {
		tables = file_get(argv[2]);
		ticks = static_cast<uint32_t>(std::atoi(argv[4]));

		std::vector<uint8_t> text = file_get(argv[3]);
		text.push_back(0);
		for (char *line = std::strtok(reinterpret_cast<char *>(text.data()), "\r\n"); line != nullptr; line = std::strtok(nullptr, "\r\n")) {
			unsigned at, held;
			(void)std::sscanf(line, "seed %x", &seed);
			(void)std::sscanf(line, "helps off %x", &helps_off);
			if (std::sscanf(line, "pad %u %x", &at, &held) == 2)
				pads.emplace_back(at, held);
		}
	}
	logic_run();
	return 0;
}
