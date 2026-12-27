## Public Types

**Line 63:** `typedef struct sprite_format_request { ... } sprite_format_request_t;`
What the program asks a sprite format to carry: priority levels, palette colours, colour calculation ratios, shadow, 8-bit dots and RGB beside palette. No prerequisite.

**Line 84:** `typedef struct sprite_format { ... } sprite_format_t;`
The sprite type the VDP2 reads the VDP1's frame buffer by, with the field positions the type puts in a colour word and the sprites' colour RAM region. No prerequisite.

## Public Functions

**Line 130:** `extern void sprite_format_set(sprite_format_t *format, const sprite_format_request_t *request, const uint8_t *numbers, const uint16_t *palettes, uint16_t palette_words, uint16_t cram_region);`
Picks the sprite type from the request, writes SPCTL's type and colour mode, priority registers, and palettes into colour RAM. Must be called after `vdp1_env_set` (which also writes SPCTL's type).

**Line 151:** `extern void sprite_format_force(sprite_format_t *format, const sprite_format_request_t *request, uint8_t type, const uint8_t *numbers, const uint16_t *palettes, uint16_t palette_words, uint16_t cram_region);`
Same as `sprite_format_set` but with the type given instead of picked; the type must hold everything the request asks. Must be called after `vdp1_env_set`.

**Line 173:** `extern uint16_t sprite_format_colour(const sprite_format_t *format, uint8_t priority, uint8_t ratio, uint16_t dot_colour, bool shadow);`
Returns a sprite's colour word (CMDCOLR) with priority, ratio, shadow and dot colour placed per the type's layout. Requires a `sprite_format_t` previously set by `sprite_format_set` or `sprite_format_force`.

**Line 188:** `extern uint16_t sprite_format_normal_shadow(const sprite_format_t *format);`
Returns the normal shadow's dot colour code (every bit of dc_bits but the lowest set to 1). Requires a `sprite_format_t` previously set.

**Line 206:** `extern uint16_t sprite_format_transparent_shadow(const sprite_format_t *format);`
Returns 0x8000, the transparent shadow's colour word, for types 2 to 7 with palette dots alone. Requires a `sprite_format_t` with shadow true and no RGB.

**Line 222:** `extern void sprite_format_shadow_set(uint16_t screens, bool transparent);`
Writes SDCTL to name which screens the shadows darken and whether the transparent shadow is on. No prerequisite beyond VDP2 being accessible.

## Minimal Example: 8-bit frame buffer, 640-dot modes

```c
#include "sprite_format.h"

void setup_sprites(void)
{
	/* 640-dot modes use 8-bit pixels: byte_dots true, 256 colours (8 bits), no RGB. */
	static const sprite_format_request_t want = {
		.priorities = 1,
		.colours    = 256,
		.ratios     = 1,
		.shadow     = false,
		.byte_dots  = true,
		.rgb        = false
	};
	static const uint8_t numbers[] = { 1 };
	sprite_format_t format;

	/* Pick type 8 (8-bit dots, 1 priority level, 1 ratio, 256 colours, no shadow). */
	sprite_format_set(&format, &want, numbers, NULL, 0, 0);
}
```