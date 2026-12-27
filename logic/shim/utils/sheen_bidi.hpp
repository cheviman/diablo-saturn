/**
 *    Name:         sheen_bidi.hpp
 *    Description:  In place of DevilutionX's: the text's characters without SheenBidi: UTF-8, whose texts are
 *                  tools/packlang.py's and checked there. A byte that begins no character is one by itself.
 *    Version:      0.2.0
 *    Created:      26-12-2026
 *    Author:       Sebastian Toyos
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

typedef uint32_t SBCodepoint;
typedef size_t SBUInteger;
#define SBCodepointInvalid 0xFFFFFFFFu

namespace devilution::sb {

inline SBCodepoint CodepointDecodeNext(std::string_view input, SBUInteger &index)
{
	if (index >= input.size())
		return SBCodepointInvalid;

	const uint8_t first = input[index++];
	if (first < 0xC0)
		return first;
	size_t more = first < 0xE0 ? 1 : first < 0xF0 ? 2 : 3;
	SBCodepoint point = first & (0x3F >> more);
	for (; more != 0 && index < input.size() && (input[index] & 0xC0) == 0x80; more--)
		point = point << 6 | (input[index++] & 0x3F);
	return point;
}

inline SBCodepoint CodepointDecodePrevious(std::string_view input, SBUInteger &index)
{
	if (index == 0 || index > input.size())
		return SBCodepointInvalid;
	do
		index--;
	while (index > 0 && (input[index] & 0xC0) == 0x80);
	SBUInteger next = index;
	return CodepointDecodeNext(input, next);
}

} // namespace devilution::sb
