#include "doctest.h"
#include <cstdint>
#include <vector>
#include "Modules/GameLoad/NameHash.h"

/*
 * The numbers an archive finds a file by, against those known for the names
 * every archive has.
 */

namespace {

// The table every archive shares.
std::vector<uint32_t> Table() {
	std::vector<uint32_t> table(0x500);
	uint32_t seed = 0x00100001;
	for (uint32_t first = 0; first < 0x100; first++) {
		for (uint32_t at = first; at < 0x500; at += 0x100) {
			seed = (seed * 125 + 3) % 0x2AAAAB;
			const uint32_t high = (seed & 0xFFFF) << 16;
			seed = (seed * 125 + 3) % 0x2AAAAB;
			table[at] = high | (seed & 0xFFFF);
		}
	}
	return table;
}

}  // namespace

TEST_CASE("A name hashes to what archives know it by") {
	const std::vector<uint32_t> table = Table();
	CHECK(NameHash::Of(table.data(), "(hash table)", 3) == 0xC3AF3770);
	CHECK(NameHash::Of(table.data(), "(block table)", 3) == 0xEC83B3A3);
	CHECK(NameHash::Of(table.data(), "(listfile)", 0) == 0x5F3DE859);
	CHECK(NameHash::Of(table.data(), "", 0) == 0x7FED7FED);
}

TEST_CASE("Letters are the same in either case, and a kind is not another") {
	const std::vector<uint32_t> table = Table();
	const char* const upper = "DATA\\GLOBAL\\MONSTERS\\AZ_09.DCC";
	const char* const mixed = "data\\Global\\Monsters\\az_09.dcc";
	for (uint32_t kind = 0; kind < 4; kind++)
		CHECK(NameHash::Of(table.data(), upper, kind) == NameHash::Of(table.data(), mixed, kind));
	CHECK(NameHash::Of(table.data(), upper, 0) != NameHash::Of(table.data(), upper, 1));
	CHECK(NameHash::Of(table.data(), upper, 1) != NameHash::Of(table.data(), upper, 2));
}
