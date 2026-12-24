#include "doctest.h"
#include <algorithm>
#include <cstring>
#include <random>
#include <string>
#include <vector>
#include "Modules/GameLoad/ReadCache.h"

/*
 * What has been read of the game's files, kept by the block under a number of
 * bytes.
 */

using namespace ReadCache;

namespace {

const uint32_t BlockSize = 100;

File FileAt(uint32_t position, uint32_t size = 1000, uint32_t archive = 0) {
	File file = { archive, position, size, BlockSize };
	return file;
}

// What a file holds, which no other file does.
std::vector<uint8_t> Contents(const File& file) {
	std::vector<uint8_t> bytes(file.size);
	for (uint32_t i = 0; i < file.size; i++)
		bytes[i] = (uint8_t)(i * 7 + i / 256 + file.position * 31 + file.archive * 101);
	return bytes;
}

void Keep(Store& store, const File& file, uint32_t first, uint32_t count) {
	const std::vector<uint8_t> bytes = Contents(file);
	const size_t start = (size_t)first * BlockSize;
	const size_t end = (std::min)(start + count * BlockSize, bytes.size());
	store.Keep(file, first, std::vector<uint8_t>(bytes.begin() + start, bytes.begin() + end));
}

// Whether a part of a file is given, which has to be as the file has it. What
// is not given has to leave where it was to go alone.
bool Gives(Store& store, const File& file, uint32_t offset, uint32_t count) {
	std::vector<uint8_t> out(count + 8, 0xCD);
	const bool given = store.Read(file, offset, count, out.data());
	const std::vector<uint8_t> bytes = Contents(file);
	if (given)
		CHECK(memcmp(out.data(), bytes.data() + offset, count) == 0);
	for (size_t at = given ? count : 0; at < out.size(); at++)
		REQUIRE(out[at] == 0xCD);
	return given;
}

// What a block costs to hold.
size_t Cost() {
	Store store(1 << 20);
	Keep(store, FileAt(1), 0, 1);
	return store.Bytes();
}

}  // namespace

TEST_CASE("Any part of a file is given once the blocks it lies in are held") {
	Store store(1 << 20);
	const File file = FileAt(1, 950);
	CHECK_FALSE(Gives(store, file, 0, 1));

	Keep(store, file, 2, 3);
	CHECK(store.Blocks() == 3);
	CHECK(Gives(store, file, 200, 300));
	CHECK(Gives(store, file, 299, 2));
	CHECK(Gives(store, file, 499, 1));
	CHECK_FALSE(Gives(store, file, 199, 2));
	CHECK_FALSE(Gives(store, file, 499, 2));
	CHECK_FALSE(Gives(store, file, 0, 950));

	Keep(store, file, 0, 10);
	CHECK(store.Blocks() == 10);
	CHECK(Gives(store, file, 0, 950));
	CHECK(Gives(store, file, 899, 51));
	CHECK(Gives(store, file, 949, 1));
	CHECK(Gives(store, file, 950, 0));
}

TEST_CASE("A file is told from another by its archive and where it is") {
	Store store(1 << 20);
	Keep(store, FileAt(1), 0, 10);
	CHECK_FALSE(Gives(store, FileAt(2), 0, 10));
	CHECK_FALSE(Gives(store, FileAt(1, 1000, 1), 0, 10));
	Keep(store, FileAt(1, 1000, 1), 0, 10);
	CHECK(Gives(store, FileAt(1), 0, 1000));
	CHECK(Gives(store, FileAt(1, 1000, 1), 0, 1000));
}

TEST_CASE("A block kept again is held once") {
	Store store(1 << 20);
	Keep(store, FileAt(1), 0, 2);
	const size_t once = store.Bytes();
	Keep(store, FileAt(1), 0, 2);
	CHECK(store.Blocks() == 2);
	CHECK(store.Bytes() == once);
}

TEST_CASE("A block kept again is not the one to make way for those kept with it") {
	Store store(Cost() * 3);
	Keep(store, FileAt(1), 0, 1);
	Keep(store, FileAt(2), 0, 2);
	Keep(store, FileAt(1), 0, 3);
	CHECK(Gives(store, FileAt(1), 0, 300));
}

TEST_CASE("The block used longest ago makes way for a new one") {
	Store store(Cost() * 3);
	const File file = FileAt(1);
	Keep(store, file, 0, 3);
	CHECK(store.Blocks() == 3);
	CHECK(store.Bytes() == Cost() * 3);

	// Used again, the oldest is the newest.
	CHECK(Gives(store, file, 0, 100));
	Keep(store, file, 3, 1);
	CHECK(store.Blocks() == 3);
	CHECK(store.Holds(file, 0));
	CHECK_FALSE(store.Holds(file, 1));
	CHECK(store.Holds(file, 2));
	CHECK(store.Holds(file, 3));

	// Of more than there is room for, the last are held.
	Keep(store, FileAt(2), 0, 10);
	CHECK(store.Blocks() == 3);
	CHECK(Gives(store, FileAt(2), 700, 300));

	Store none(0);
	Keep(none, file, 0, 1);
	CHECK(none.Blocks() == 0);
	CHECK(none.Bytes() == 0);
}

TEST_CASE("A cleared store holds nothing") {
	Store store(1 << 20);
	Keep(store, FileAt(1), 0, 10);
	store.Clear();
	CHECK(store.Blocks() == 0);
	CHECK(store.Bytes() == 0);
	CHECK_FALSE(Gives(store, FileAt(1), 0, 1));
	Keep(store, FileAt(1), 0, 10);
	CHECK(Gives(store, FileAt(1), 0, 1000));
}

TEST_CASE("Many reads stay under what the store may hold, and are given as they were kept") {
	Store store(64 * 1024);
	std::mt19937 random(1);
	int given = 0;
	for (int i = 0; i < 20000; i++) {
		const uint32_t position = random() % 60;
		const File file = FileAt(position, 1 + position * 37, random() % 2);
		const uint32_t offset = random() % file.size;
		const uint32_t count = 1 + random() % (file.size - offset);
		if (Gives(store, file, offset, count)) {
			given++;
		} else {
			const uint32_t first = offset / BlockSize;
			Keep(store, file, first, (offset + count - 1) / BlockSize - first + 1);
			CHECK(Gives(store, file, offset, count));
		}
		REQUIRE(store.Bytes() <= 64 * 1024);
	}
	CHECK(given > 1000);
	CHECK(store.Blocks() > 100);
}
