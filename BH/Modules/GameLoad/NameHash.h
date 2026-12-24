#pragma once
#include <cstdint>

/*
 * How the game's archives turn a file's name into the numbers they find it by.
 *
 * Pure.
 */
namespace NameHash {

// One of the numbers of a name, by its kind: 0 for where to start looking, 1 and
// 2 for telling the name from others found there, and 3 for a key. The table is
// the one every archive shares, 256 numbers to a kind. Letters are the same in
// either case.
inline uint32_t Of(const uint32_t* table, const char* name, uint32_t kind) {
	uint32_t hash = 0x7FED7FED;
	uint32_t seed = 0xEEEEEEEE;
	for (; *name; name++) {
		int letter = (signed char)*name;
		if (letter >= 'a' && letter <= 'z')
			letter += 'A' - 'a';
		hash = (hash + seed) ^ table[(int)(kind << 8) + letter];
		seed = letter + hash + seed * 33 + 3;
	}
	return hash;
}

}
