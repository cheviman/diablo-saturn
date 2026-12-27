/**
 *    Name:         inflate.h
 *    Description:  Deflate without its wrapper, for the pieces of a few KB of tools/packui.py and tools/packlang.py.
 *    Version:      0.1.0
 *    Created:      27-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns where the output ends. Matches may reach into what is before `out`. */
uint8_t *inflate(const uint8_t *in, uint8_t *out);

#ifdef __cplusplus
}
#endif
