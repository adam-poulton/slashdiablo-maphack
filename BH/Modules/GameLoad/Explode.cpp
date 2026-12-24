#include "Explode.h"
#include <cstring>

namespace Explode {

namespace {

// Each kind of symbol as the lengths in bits of its codes: a run is a byte, how
// many more symbols have the length in its upper half and the length in its
// lower.
const uint8_t LiteralRuns[] = {
	11, 124, 8, 7, 28, 7, 188, 13, 76, 4, 10, 8, 12, 10, 12, 10, 8, 23, 8,
	9, 7, 6, 7, 8, 7, 6, 55, 8, 23, 24, 12, 11, 7, 9, 11, 12, 6, 7, 22, 5,
	7, 24, 6, 11, 9, 6, 7, 22, 7, 11, 38, 7, 9, 8, 25, 11, 8, 11, 9, 12,
	8, 12, 5, 38, 5, 38, 5, 11, 7, 5, 6, 21, 6, 10, 53, 8, 7, 24, 10, 27,
	44, 253, 253, 253, 252, 252, 252, 13, 12, 45, 12, 45, 12, 61, 12, 45,
	44, 173
};
const uint8_t LengthRuns[] = { 2, 35, 36, 53, 38, 23 };
const uint8_t DistanceRuns[] = { 2, 20, 53, 230, 247, 151, 248 };

const unsigned int LiteralBits = 13;
const unsigned int LengthBits = 7;
const unsigned int DistanceBits = 8;

// What a length symbol stands for: a length, and how many bits more to add.
const uint16_t LengthBase[16] = { 3, 2, 4, 5, 6, 7, 8, 9, 10, 12, 16, 24, 40, 72, 136, 264 };
const uint8_t LengthExtra[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8 };
const unsigned int EndLength = 519;

// Symbols by the bits next in the data, however many of those are the symbol's.
template <unsigned int Bits>
struct Codes {
	uint8_t symbol[1 << Bits];
	uint8_t length[1 << Bits];		// 0 for bits that are no symbol

	Codes(const uint8_t* runs, size_t count) {
		memset(symbol, 0, sizeof(symbol));
		memset(length, 0, sizeof(length));
		uint8_t lengths[256];
		unsigned int symbols = 0;
		for (size_t i = 0; i < count; i++)
			for (unsigned int more = (runs[i] >> 4) + 1; more > 0; more--)
				lengths[symbols++] = runs[i] & 15;

		// Codes are handed out shortest first, and to symbols in their order.
		// Each is kept from its first bit on and with every bit turned over.
		unsigned int code = 0;
		for (unsigned int bits = 1; bits <= Bits; bits++, code <<= 1) {
			for (unsigned int s = 0; s < symbols; s++) {
				if (lengths[s] != bits)
					continue;
				unsigned int first = 0;
				for (unsigned int bit = 0; bit < bits; bit++)
					if (!(code >> (bits - 1 - bit) & 1))
						first |= 1 << bit;
				for (unsigned int next = first; next < (1u << Bits); next += 1 << bits) {
					symbol[next] = (uint8_t)s;
					length[next] = (uint8_t)bits;
				}
				code++;
			}
		}
	}
};

struct AllCodes {
	Codes<LiteralBits> literals;
	Codes<LengthBits> lengths;
	Codes<DistanceBits> distances;

	AllCodes() : literals(LiteralRuns, sizeof(LiteralRuns)), lengths(LengthRuns, sizeof(LengthRuns)),
		distances(DistanceRuns, sizeof(DistanceRuns)) {}
};

// The packed data a bit at a time, lowest first, with zeros after its end.
class BitReader {
public:
	BitReader(const uint8_t* at, const uint8_t* end) : at(at), end(end), held(0), count(0), made(0) {}

	// Makes 25 bits or more ready, which is more than any one symbol takes with
	// what goes with it.
	void Fill() {
		while (count <= 24) {
			if (at < end)
				held |= (uint32_t)*at++ << count;
			else
				made += 8;
			count += 8;
		}
	}

	unsigned int Take(unsigned int bits) {
		const unsigned int taken = held & ((1u << bits) - 1);
		held >>= bits;
		count -= bits;
		return taken;
	}

	// The symbol next in the data, or -1 for bits that are none.
	template <unsigned int Bits>
	int Symbol(const Codes<Bits>& codes) {
		const unsigned int next = held & ((1u << Bits) - 1);
		const unsigned int bits = codes.length[next];
		if (!bits)
			return -1;
		held >>= bits;
		count -= bits;
		return codes.symbol[next];
	}

	// Whether more has been taken than the data had.
	bool PastEnd() const { return count < made; }

private:
	const uint8_t* at;
	const uint8_t* end;
	uint32_t held;
	unsigned int count;		// of the bits held
	unsigned int made;		// of those, the ones from after the end
};

}  // namespace

int Unpack(const uint8_t* packed, size_t length, uint8_t* out, size_t room) {
	static const AllCodes codes;

	if (length < 2 || packed[0] > 1 || packed[1] < 4 || packed[1] > 6)
		return -1;
	const bool codedLiterals = packed[0] == 1;
	const unsigned int nearBits = packed[1];
	BitReader bits(packed + 2, packed + length);

	size_t given = 0;
	while (given < room) {
		bits.Fill();
		if (!bits.Take(1)) {
			const int literal = codedLiterals ? bits.Symbol(codes.literals) : (int)bits.Take(8);
			if (literal < 0 || bits.PastEnd())
				return -1;
			out[given++] = (uint8_t)literal;
			continue;
		}

		const int lengthSymbol = bits.Symbol(codes.lengths);
		if (lengthSymbol < 0)
			return -1;
		const unsigned int copied = LengthBase[lengthSymbol] + bits.Take(LengthExtra[lengthSymbol]);
		if (copied == EndLength)
			return bits.PastEnd() ? -1 : (int)given;

		bits.Fill();
		const int distanceSymbol = bits.Symbol(codes.distances);
		if (distanceSymbol < 0)
			return -1;
		const unsigned int lowBits = copied == 2 ? 2 : nearBits;
		const size_t back = ((size_t)distanceSymbol << lowBits) + bits.Take(lowBits) + 1;
		if (bits.PastEnd() || back > given || copied > room - given)
			return -1;
		// A byte at a time: what is copied can reach into what it is making.
		for (unsigned int i = 0; i < copied; i++, given++)
			out[given] = out[given - back];
	}
	return (int)given;
}

}
