/**
 *    Name:         sheen_bidi.hpp
 *    Description:  In place of DevilutionX's: the text's characters without SheenBidi. A byte is a character: the game's own text is ASCII.
 *    Version:      0.1.0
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
	return index < input.size() ? static_cast<uint8_t>(input[index++]) : SBCodepointInvalid;
}

inline SBCodepoint CodepointDecodePrevious(std::string_view input, SBUInteger &index)
{
	return index > 0 && index <= input.size() ? static_cast<uint8_t>(input[--index]) : SBCodepointInvalid;
}

} // namespace devilution::sb
