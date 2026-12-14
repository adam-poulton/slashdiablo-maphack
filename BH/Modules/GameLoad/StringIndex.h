#pragma once
#include <vector>

/*
 * An index over a string table of the game's (a .tbl file as D2Lang holds it
 * in memory), which finds a string by its key where the game's own search
 * would and without the search.
 *
 * The game's table is a hash table with linear probing whose search does not
 * stop at an empty slot: a key the table does not hold costs `maxTries` probes,
 * and the tables the game ships with are full, so that is thousands. Every key
 * is looked for in the patch's table, then the expansion's, then the original
 * game's, so most lookups miss before they hit. The game reads its data tables
 * again for every game it starts, with a lookup for each name in them.
 *
 * Pure.
 */
namespace StringIndex {

#pragma pack(push, 1)
// The head of a table. A slot number for each string follows it, in the order
// of the strings, and then the slots.
struct Header {
	unsigned short crc;
	unsigned short strings;
	unsigned int slots;
	unsigned char version;
	unsigned int dataStart;
	unsigned int maxTries;
	unsigned int fileSize;
};

struct Slot {
	unsigned char used;				// 1 where the slot holds a string
	unsigned short string;			// the string's place among the table's
	unsigned int hash;
	unsigned int keyOffset;			// from the head of the table
	unsigned int textOffset;
	unsigned short textLength;
};
#pragma pack(pop)

static_assert(sizeof(Header) == 0x15, "string table header layout");
static_assert(sizeof(Slot) == 0x11, "string table slot layout");

const int NotFound = -1;

const Slot* SlotAt(const Header* table, unsigned int slot);

// The slot a key's search starts at: D2Lang's hash of the key.
unsigned int Hash(const char* key, unsigned int slots);

// The slot the game's search for a key ends at, by the game's search.
int Search(const Header* table, const char* key);

class Index {
public:
	Index() : table(0), mask(0) {}

	void Build(const Header* table);

	// Whether this was built from the table: the same one at the same place.
	// A table is read again for each game, to wherever it is put.
	bool Covers(const Header* table) const;

	// What Search gives for the table this was built from.
	int Find(const char* key) const;

private:
	const Header* table;
	Header head;
	std::vector<int> buckets;		// a slot number and one, or zero where empty
	unsigned int mask;
};

// The indexes of the few tables the game holds at a time, each built when its
// table is first asked of. The one asked of longest ago makes way for a new one.
class Cache {
public:
	Cache() : asked(), clock(0) {}

	// What Search gives.
	int Find(const Header* table, const char* key);

private:
	static const unsigned int Held = 4;
	Index indexes[Held];
	unsigned long long asked[Held];
	unsigned long long clock;
};

}
