#include "doctest.h"
#include <cstring>
#include <string>
#include <vector>
#include "Modules/GameLoad/StringIndex.h"

/*
 * The index over a string table, held to the search the game makes of one.
 */

using namespace StringIndex;

namespace {

struct Placed {
	std::string key;
	int slot;			// where it is put, or -1 for where its search first finds room
};

// A table as the game holds one, with a string for each key.
class Table {
public:
	Table(unsigned int slots, unsigned int maxTries, const std::vector<Placed>& placed,
			unsigned short crc = 0) {
		std::vector<Slot> held(slots);
		memset(held.data(), 0, held.size() * sizeof(Slot));
		std::string keys;
		const unsigned int keysAt = sizeof(Header) + placed.size() * sizeof(unsigned short)
			+ slots * sizeof(Slot);

		for (size_t i = 0; i < placed.size(); i++) {
			unsigned int slot = placed[i].slot >= 0 ? (unsigned int)placed[i].slot
				: Hash(placed[i].key.c_str(), slots);
			while (placed[i].slot < 0 && held[slot].used)
				slot = (slot + 1) % slots;
			REQUIRE_FALSE(held[slot].used);
			held[slot].used = 1;
			held[slot].string = (unsigned short)i;
			held[slot].keyOffset = keysAt + keys.length();
			keys += placed[i].key;
			keys += '\0';
		}

		Header head;
		head.crc = crc;
		head.strings = (unsigned short)placed.size();
		head.slots = slots;
		head.version = 1;
		head.dataStart = keysAt;
		head.maxTries = maxTries;
		head.fileSize = keysAt + keys.length();

		bytes.resize(head.fileSize);
		memcpy(bytes.data(), &head, sizeof(Header));
		memcpy(bytes.data() + sizeof(Header) + placed.size() * sizeof(unsigned short),
			held.data(), slots * sizeof(Slot));
		memcpy(bytes.data() + keysAt, keys.data(), keys.length());
	}

	const Header* Head() const { return (const Header*)bytes.data(); }

	// Puts another table's bytes where this one's are, as a table read again
	// to the same place is.
	void Become(const Table& other) {
		REQUIRE(other.bytes.size() <= bytes.size());
		memcpy(bytes.data(), other.bytes.data(), other.bytes.size());
	}

private:
	std::vector<unsigned char> bytes;
};

std::vector<Placed> Keys(unsigned int count, const char* prefix = "key") {
	std::vector<Placed> placed;
	for (unsigned int i = 0; i < count; i++)
		placed.push_back({ prefix + std::to_string(i * 7919u), -1 });
	return placed;
}

int Indexed(const Table& table, const char* key) {
	Index index;
	index.Build(table.Head());
	return index.Find(key);
}

}  // namespace

TEST_CASE("A key's search starts where D2Lang's hash of it says") {
	CHECK(Hash("", 1000) == 0);
	CHECK(Hash("a", 1000) == 97);
	CHECK(Hash("ab", 100000) == (97 << 4) + 98);
	CHECK(Hash("ab", 1000) == ((97 << 4) + 98) % 1000);
	// A character is added with its sign, and what reaches the top four bits is
	// folded back in.
	CHECK(Hash("\xE9", 0x10000000) == 0x0FFFFF19);
	CHECK(Hash("abcdefgh", 0x7FFFFFFF) == 0x089ABAA8);
	// As the tables the game ships with record them, for tables of their sizes.
	CHECK(Hash("WarrivAct1IntroGossip1", 5393) == 4965);
	CHECK(Hash("Strength", 2819) == 2211);
}

TEST_CASE("Every key of a full table is found where the game's search finds it") {
	// As full as the tables the game ships with, where a search runs most of
	// the table before it gives up.
	const std::vector<Placed> placed = Keys(1200);
	Table table(1202, 1150, placed);
	Index index;
	index.Build(table.Head());

	unsigned int found = 0;
	for (const Placed& one : placed) {
		int slot = Search(table.Head(), one.key.c_str());
		CHECK_MESSAGE(index.Find(one.key.c_str()) == slot, one.key);
		if (slot != NotFound) {
			found++;
			CHECK(one.key == (const char*)table.Head() + SlotAt(table.Head(), slot)->keyOffset);
		}
	}
	CHECK(found > 1100);

	for (const Placed& one : Keys(300, "other")) {
		CHECK(Search(table.Head(), one.key.c_str()) == NotFound);
		CHECK(index.Find(one.key.c_str()) == NotFound);
	}
	CHECK(index.Find("") == NotFound);
}

TEST_CASE("A string the search gives up before reaching is not found") {
	const unsigned int slots = 50;
	const unsigned int start = Hash("far", slots);
	Table reached(slots, 4, { { "far", (int)((start + 3) % slots) } });
	CHECK(Search(reached.Head(), "far") == (int)((start + 3) % slots));
	CHECK(Indexed(reached, "far") == (int)((start + 3) % slots));

	Table missed(slots, 4, { { "far", (int)((start + 4) % slots) } });
	CHECK(Search(missed.Head(), "far") == NotFound);
	CHECK(Indexed(missed, "far") == NotFound);

	Table never(slots, 0, { { "far", (int)start } });
	CHECK(Search(never.Head(), "far") == NotFound);
	CHECK(Indexed(never, "far") == NotFound);
}

TEST_CASE("Of two strings under one key, the one the search reaches first is found") {
	const unsigned int slots = 50;
	const unsigned int start = Hash("twice", slots);
	const int nearer = (int)((start + 2) % slots);
	const int further = (int)((start + 30) % slots);

	Table nearFirst(slots, slots, { { "twice", nearer }, { "twice", further } });
	CHECK(Search(nearFirst.Head(), "twice") == nearer);
	CHECK(Indexed(nearFirst, "twice") == nearer);

	Table farFirst(slots, slots, { { "twice", further }, { "twice", nearer } });
	CHECK(Search(farFirst.Head(), "twice") == nearer);
	CHECK(Indexed(farFirst, "twice") == nearer);

	// A search that wraps past the end of the table reaches the slots before
	// where it started last.
	const int behind = (int)((start + slots - 1) % slots);
	Table wrapped(slots, slots, { { "twice", behind }, { "twice", further } });
	CHECK(Search(wrapped.Head(), "twice") == further);
	CHECK(Indexed(wrapped, "twice") == further);

	// The nearer of two is the one found even where the search stops short of
	// the other.
	Table cut(slots, 10, { { "twice", further }, { "twice", nearer } });
	CHECK(Search(cut.Head(), "twice") == nearer);
	CHECK(Indexed(cut, "twice") == nearer);
}

TEST_CASE("A slot that is not in use holds no string") {
	Table table(20, 20, { { "one", -1 }, { "two", -1 } });
	int slot = Search(table.Head(), "two");
	REQUIRE(slot != NotFound);
	const_cast<Slot*>(SlotAt(table.Head(), slot))->used = 0;
	CHECK(Search(table.Head(), "two") == NotFound);
	CHECK(Indexed(table, "two") == NotFound);
	CHECK(Indexed(table, "one") == Search(table.Head(), "one"));
}

TEST_CASE("A table with no slots holds nothing") {
	Table table(0, 10, {});
	CHECK(Search(table.Head(), "any") == NotFound);
	CHECK(Indexed(table, "any") == NotFound);
}

TEST_CASE("An index covers the table it was built from and no other") {
	Table table(20, 20, { { "one", -1 } });
	Table same(20, 20, { { "one", -1 } });
	Index index;
	CHECK_FALSE(index.Covers(table.Head()));
	index.Build(table.Head());
	CHECK(index.Covers(table.Head()));
	CHECK_FALSE(index.Covers(same.Head()));

	Table other(20, 20, { { "two", -1 } }, 0x1234);
	table.Become(other);
	CHECK_FALSE(index.Covers(table.Head()));
}

TEST_CASE("Each table asked of is searched through an index of its own") {
	Table first(40, 40, Keys(30, "first"));
	Table second(40, 40, Keys(30, "second"));
	Table third(40, 40, Keys(30, "third"));
	Cache cache;
	for (int round = 0; round < 3; round++) {
		for (const Table* table : { &first, &second, &third }) {
			for (const char* prefix : { "first", "second", "third" }) {
				for (const Placed& one : Keys(30, prefix))
					CHECK(cache.Find(table->Head(), one.key.c_str())
						== Search(table->Head(), one.key.c_str()));
			}
		}
	}
}

TEST_CASE("A table read again to the same place is indexed again") {
	Table table(40, 40, Keys(30, "before"), 1);
	Table after(40, 40, Keys(30, "after"), 2);
	Cache cache;
	const std::string before = Keys(30, "before")[3].key;
	const std::string later = Keys(30, "after")[3].key;
	CHECK(cache.Find(table.Head(), before.c_str()) != NotFound);
	CHECK(cache.Find(table.Head(), later.c_str()) == NotFound);

	table.Become(after);
	CHECK(cache.Find(table.Head(), before.c_str()) == NotFound);
	CHECK(cache.Find(table.Head(), later.c_str()) == Search(table.Head(), later.c_str()));
	CHECK(cache.Find(table.Head(), later.c_str()) != NotFound);
}

TEST_CASE("More tables than are held at a time are all still found in") {
	std::vector<Table> tables;
	for (int i = 0; i < 9; i++)
		tables.push_back(Table(40, 40, Keys(30, ("table" + std::to_string(i)).c_str()), (unsigned short)i));
	Cache cache;
	for (int round = 0; round < 3; round++) {
		for (int i = 0; i < 9; i++) {
			const std::string key = Keys(30, ("table" + std::to_string(i)).c_str())[11].key;
			CHECK(cache.Find(tables[i].Head(), key.c_str()) == Search(tables[i].Head(), key.c_str()));
			CHECK(cache.Find(tables[i].Head(), key.c_str()) != NotFound);
		}
	}
}
