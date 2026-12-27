/**
 *    Name:         language.h
 *    Description:  The game's two languages: English, which is what DevilutionX's code has, and Spanish, out of tools/packlang.py's file.
 *                  utils/language.h is DevilutionX's own, and its functions are language.cpp's too.
 *    Version:      0.1.0
 *    Created:      27-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* SPANISH.BIN, which stays where it is. Without it everything is in English. */
void language_file(const uint8_t *file);
void language_spanish_set(bool spanish);
bool language_spanish(void);
/* In the language of now, or as it came when it has no other. A speech is there until the next one is asked for; the rest, always. */
const char *language_text(const char *english);

#ifdef __cplusplus
}
#endif
