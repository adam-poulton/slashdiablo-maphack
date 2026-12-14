#include "doctest.h"
#include <string>
#include "Modules/GameLoad/ReadCache.h"

/*
 * What the game's reads gave, kept under a number of bytes.
 */

using namespace ReadCache;

namespace {

Key Read(const std::string& file, unsigned int offset, unsigned int count,
		unsigned int size = 1000, const std::string& archive = "d2data.mpq") {
	Key key;
	key.file = file;
	key.archive = archive;
	key.size = size;
	key.offset = offset;
	key.count = count;
	return key;
}

void Keep(Store& store, const Key& key, const std::string& bytes) {
	store.Keep(key, bytes.data(), bytes.length());
}

std::string Found(Store& store, const Key& key) {
	const std::string* bytes = store.Find(key);
	return bytes ? *bytes : "(none)";
}

// What a read of so many bytes of a file with a five letter name costs.
size_t Cost(size_t bytes) {
	Store store(1 << 20);
	Keep(store, Read("a.dt1", 0, 1), std::string(bytes, 'x'));
	return store.Bytes();
}

}  // namespace

TEST_CASE("A read gives again what it gave") {
	Store store(1 << 20);
	CHECK(store.Find(Read("a.dt1", 0, 4)) == NULL);

	Keep(store, Read("a.dt1", 0, 4), "abcd");
	CHECK(Found(store, Read("a.dt1", 0, 4)) == "abcd");
	CHECK(store.Reads() == 1);

	// What a read gave can be less than was asked for, and can hold anything.
	Keep(store, Read("a.dt1", 996, 64), std::string("\0\xFF\0z", 4));
	CHECK(Found(store, Read("a.dt1", 996, 64)) == std::string("\0\xFF\0z", 4));
	Keep(store, Read("a.dt1", 1000, 8), "");
	REQUIRE(store.Find(Read("a.dt1", 1000, 8)) != NULL);
	CHECK(store.Find(Read("a.dt1", 1000, 8))->empty());
}

TEST_CASE("A read is told from another by its file, its archive and the part asked for") {
	Store store(1 << 20);
	Keep(store, Read("a.dt1", 0, 4), "abcd");
	CHECK(store.Find(Read("b.dt1", 0, 4)) == NULL);
	CHECK(store.Find(Read("a.dt1", 1, 4)) == NULL);
	CHECK(store.Find(Read("a.dt1", 0, 5)) == NULL);
	CHECK(store.Find(Read("a.dt1", 0, 4, 1001)) == NULL);
	CHECK(store.Find(Read("a.dt1", 0, 4, 1000, "d2exp.mpq")) == NULL);

	Keep(store, Read("a.dt1", 0, 4, 1000, "d2exp.mpq"), "wxyz");
	CHECK(Found(store, Read("a.dt1", 0, 4)) == "abcd");
	CHECK(Found(store, Read("a.dt1", 0, 4, 1000, "d2exp.mpq")) == "wxyz");
}

TEST_CASE("A read kept again holds what it gave last") {
	Store store(1 << 20);
	Keep(store, Read("a.dt1", 0, 4), "abcd");
	const size_t once = store.Bytes();
	Keep(store, Read("a.dt1", 0, 4), "efgh");
	CHECK(Found(store, Read("a.dt1", 0, 4)) == "efgh");
	CHECK(store.Reads() == 1);
	CHECK(store.Bytes() == once);
}

TEST_CASE("The read asked for longest ago makes way for a new one") {
	const size_t each = Cost(100);
	Store store(each * 3);
	const std::string bytes(100, 'x');
	Keep(store, Read("a.dt1", 0, 100), bytes);
	Keep(store, Read("b.dt1", 0, 100), bytes);
	Keep(store, Read("c.dt1", 0, 100), bytes);
	CHECK(store.Reads() == 3);
	CHECK(store.Bytes() == each * 3);

	// Asked for again, the oldest is the newest.
	CHECK(store.Find(Read("a.dt1", 0, 100)) != NULL);
	Keep(store, Read("d.dt1", 0, 100), bytes);
	CHECK(store.Reads() == 3);
	CHECK(store.Find(Read("b.dt1", 0, 100)) == NULL);
	CHECK(store.Find(Read("a.dt1", 0, 100)) != NULL);
	CHECK(store.Find(Read("c.dt1", 0, 100)) != NULL);
	CHECK(store.Find(Read("d.dt1", 0, 100)) != NULL);

	// A large read takes the room of as many as it needs.
	Keep(store, Read("e.dt1", 0, 250), std::string(250, 'y'));
	CHECK(store.Reads() == 2);
	CHECK(store.Find(Read("e.dt1", 0, 250)) != NULL);
	CHECK(store.Find(Read("d.dt1", 0, 100)) != NULL);
	CHECK(store.Bytes() <= each * 3);
}

TEST_CASE("A read too large to hold is not kept, and costs nothing held") {
	const size_t each = Cost(100);
	Store store(each * 2);
	Keep(store, Read("a.dt1", 0, 100), std::string(100, 'x'));
	Keep(store, Read("b.dt1", 0, 5000), std::string(5000, 'y'));
	CHECK(store.Find(Read("b.dt1", 0, 5000)) == NULL);
	CHECK(store.Find(Read("a.dt1", 0, 100)) != NULL);
	CHECK(store.Reads() == 1);

	// One kept before, and too large now, is let go of.
	Keep(store, Read("a.dt1", 0, 100), std::string(5000, 'z'));
	CHECK(store.Find(Read("a.dt1", 0, 100)) == NULL);
	CHECK(store.Reads() == 0);
	CHECK(store.Bytes() == 0);

	Store none(0);
	Keep(none, Read("a.dt1", 0, 1), "x");
	CHECK(none.Reads() == 0);
}

TEST_CASE("A cleared store holds nothing") {
	Store store(1 << 20);
	Keep(store, Read("a.dt1", 0, 4), "abcd");
	Keep(store, Read("b.dt1", 0, 4), "abcd");
	store.Clear();
	CHECK(store.Reads() == 0);
	CHECK(store.Bytes() == 0);
	CHECK(store.Find(Read("a.dt1", 0, 4)) == NULL);
	Keep(store, Read("a.dt1", 0, 4), "abcd");
	CHECK(Found(store, Read("a.dt1", 0, 4)) == "abcd");
}

TEST_CASE("Many reads stay under what the store may hold") {
	Store store(64 * 1024);
	for (unsigned int i = 0; i < 5000; i++) {
		Keep(store, Read("file" + std::to_string(i % 700) + ".dcc", i * 13 % 4096, 64 + i % 512),
			std::string(64 + i % 512, (char)i));
		CHECK(store.Bytes() <= 64 * 1024);
	}
	CHECK(store.Reads() > 50);
	// The last kept is still there, with what it gave.
	const unsigned int last = 4999;
	CHECK(Found(store, Read("file" + std::to_string(last % 700) + ".dcc", last * 13 % 4096, 64 + last % 512))
		== std::string(64 + last % 512, (char)last));
}

TEST_CASE("ReadCache: a smaller size lets go of what was asked for longest ago") {
	Store store(4000);
	Keep(store, Read("a", 0, 500), std::string(500, 'a'));
	Keep(store, Read("b", 0, 500), std::string(500, 'b'));
	Keep(store, Read("c", 0, 500), std::string(500, 'c'));
	CHECK(Found(store, Read("a", 0, 500)) == std::string(500, 'a'));

	store.Resize(1600);
	CHECK(store.Bytes() <= 1600);
	CHECK(store.Reads() == 2);
	CHECK(Found(store, Read("b", 0, 500)) == "(none)");
	CHECK(Found(store, Read("a", 0, 500)) == std::string(500, 'a'));
	CHECK(Found(store, Read("c", 0, 500)) == std::string(500, 'c'));

	store.Resize(4000);
	Keep(store, Read("b", 0, 500), std::string(500, 'b'));
	CHECK(store.Reads() == 3);
}
