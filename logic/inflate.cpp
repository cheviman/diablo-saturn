/**
 *    Name:         inflate.cpp
 *    Description:  inflate.h's work.
 *    Version:      0.1.0
 *    Created:      27-12-2026
 *    Author:       Sebastian Toyos
 */
#include "inflate.h"

#include <cstring>

namespace {

/* Deflate without its wrapper, canonical codes read a bit at a time: small, and what it unpacks is a few KB. */
struct Bits {
	const uint8_t *in;
	uint32_t held;
	int count;
};

uint32_t Take(Bits &bits, int count)
{
	while (bits.count < count) {
		bits.held |= static_cast<uint32_t>(*bits.in++) << bits.count;
		bits.count += 8;
	}
	const uint32_t value = bits.held & ((1u << count) - 1);
	bits.held >>= count;
	bits.count -= count;
	return value;
}

struct Codes {
	uint16_t count[16];
	uint16_t symbol[288];
};

void CodesMake(Codes &codes, const uint8_t *lengths, int count)
{
	uint16_t at[16];
	std::memset(codes.count, 0, sizeof(codes.count));
	for (int i = 0; i < count; i++)
		codes.count[lengths[i]]++;
	codes.count[0] = 0;
	at[1] = 0;
	for (int i = 1; i < 15; i++)
		at[i + 1] = at[i] + codes.count[i];
	for (int i = 0; i < count; i++) {
		if (lengths[i] != 0)
			codes.symbol[at[lengths[i]]++] = i;
	}
}

int Decode(Bits &bits, const Codes &codes)
{
	int code = 0, first = 0, index = 0;
	for (int length = 1; length < 16; length++) {
		code |= Take(bits, 1);
		const int count = codes.count[length];
		if (code - first < count)
			return codes.symbol[index + code - first];
		index += count;
		first = (first + count) << 1;
		code <<= 1;
	}
	return 256;
}

} // namespace

extern "C" uint8_t *inflate(const uint8_t *in, uint8_t *out)
{
	static const uint16_t LengthBase[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
	static const uint8_t LengthExtra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
	static const uint16_t DistanceBase[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
	static const uint8_t DistanceExtra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
	static const uint8_t Order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

	Bits bits { in, 0, 0 };
	Codes literals, distances;
	uint8_t lengths[320];
	bool last;
	do {
		last = Take(bits, 1) != 0;
		const uint32_t kind = Take(bits, 2);
		if (kind == 0) {
			bits.held = 0;
			bits.count = 0;
			uint32_t size = bits.in[0] | bits.in[1] << 8;
			bits.in += 4;
			std::memcpy(out, bits.in, size);
			out += size;
			bits.in += size;
			continue;
		}
		if (kind == 1) {
			for (int i = 0; i < 288; i++)
				lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
			CodesMake(literals, lengths, 288);
			std::memset(lengths, 5, 30);
			CodesMake(distances, lengths, 30);
		} else {
			const int literalCount = Take(bits, 5) + 257;
			const int distanceCount = Take(bits, 5) + 1;
			const int codeCount = Take(bits, 4) + 4;
			std::memset(lengths, 0, 19);
			for (int i = 0; i < codeCount; i++)
				lengths[Order[i]] = Take(bits, 3);
			CodesMake(literals, lengths, 19);
			for (int i = 0; i < literalCount + distanceCount;) {
				const int symbol = Decode(bits, literals);
				if (symbol < 16) {
					lengths[i++] = symbol;
					continue;
				}
				const uint8_t value = symbol == 16 ? lengths[i - 1] : 0;
				int repeat = symbol == 16 ? Take(bits, 2) + 3 : symbol == 17 ? Take(bits, 3) + 3 : Take(bits, 7) + 11;
				while (repeat-- > 0)
					lengths[i++] = value;
			}
			CodesMake(literals, lengths, literalCount);
			CodesMake(distances, lengths + literalCount, distanceCount);
		}
		for (;;) {
			const int symbol = Decode(bits, literals);
			if (symbol == 256)
				break;
			if (symbol < 256) {
				*out++ = symbol;
				continue;
			}
			int length = LengthBase[symbol - 257] + Take(bits, LengthExtra[symbol - 257]);
			const int code = Decode(bits, distances);
			const uint8_t *from = out - (DistanceBase[code] + Take(bits, DistanceExtra[code]));
			while (length-- > 0)
				*out++ = *from++;
		}
	} while (!last);
	return out;
}
