#include "StringIndex.h"
#include <cstring>

namespace StringIndex {

namespace {

const char* KeyOf(const Header* table, const Slot* slot) {
	return (const char*)table + slot->keyOffset;
}

// How many probes into its search a key in a slot is reached at, less one.
unsigned int Distance(const Header* table, unsigned int slot, const char* key) {
	return (slot + table->slots - Hash(key, table->slots)) % table->slots;
}

unsigned int Bucket(const char* key) {
	unsigned int hash = 2166136261u;
	for (; *key; key++)
		hash = (hash ^ (unsigned char)*key) * 16777619u;
	return hash;
}

}  // namespace

const Slot* SlotAt(const Header* table, unsigned int slot) {
	const unsigned char* slots = (const unsigned char*)table + sizeof(Header)
		+ table->strings * sizeof(unsigned short);
	return (const Slot*)(slots + slot * sizeof(Slot));
}

unsigned int Hash(const char* key, unsigned int slots) {
	unsigned int hash = 0;
	for (; *key; key++) {
		hash = (hash << 4) + (int)(signed char)*key;
		unsigned int top = hash & 0xF0000000;
		if (top)
			hash = ((top >> 24) ^ hash) & 0x0FFFFFFF;
	}
	return hash % slots;
}

int Search(const Header* table, const char* key) {
	if (!table->slots)
		return NotFound;
	unsigned int slot = Hash(key, table->slots);
	for (unsigned int tries = 0; tries < table->maxTries; tries++) {
		const Slot* at = SlotAt(table, slot);
		if (at->used == 1 && strcmp(KeyOf(table, at), key) == 0)
			return (int)slot;
		slot = (slot + 1) % table->slots;
	}
	return NotFound;
}

void Index::Build(const Header* from) {
	table = from;
	head = *from;
	buckets.clear();
	mask = 0;
	if (!head.slots)
		return;

	unsigned int size = 16;
	while (size < head.slots * 2)
		size *= 2;
	buckets.assign(size, 0);
	mask = size - 1;

	for (unsigned int slot = 0; slot < head.slots; slot++) {
		const Slot* at = SlotAt(table, slot);
		if (at->used != 1 || at->keyOffset >= head.fileSize)
			continue;
		const char* key = KeyOf(table, at);
		// The search gives up before it reaches a string this far from where
		// its key starts.
		unsigned int distance = Distance(table, slot, key);
		if (distance >= head.maxTries)
			continue;

		unsigned int bucket = Bucket(key) & mask;
		while (buckets[bucket]) {
			unsigned int held = (unsigned int)buckets[bucket] - 1;
			if (strcmp(KeyOf(table, SlotAt(table, held)), key) == 0)
				break;
			bucket = (bucket + 1) & mask;
		}
		// Of two strings under one key, the search reaches the nearer first.
		if (!buckets[bucket] || distance < Distance(table, (unsigned int)buckets[bucket] - 1, key))
			buckets[bucket] = (int)slot + 1;
	}
}

bool Index::Covers(const Header* other) const {
	return table && other == table && memcmp(other, &head, sizeof(Header)) == 0;
}

int Index::Find(const char* key) const {
	if (buckets.empty())
		return NotFound;
	for (unsigned int bucket = Bucket(key) & mask; buckets[bucket]; bucket = (bucket + 1) & mask) {
		int slot = buckets[bucket] - 1;
		if (strcmp(KeyOf(table, SlotAt(table, slot)), key) == 0)
			return slot;
	}
	return NotFound;
}

int Cache::Find(const Header* table, const char* key) {
	clock++;
	unsigned int oldest = 0;
	for (unsigned int i = 0; i < Held; i++) {
		if (indexes[i].Covers(table)) {
			asked[i] = clock;
			return indexes[i].Find(key);
		}
		if (asked[i] < asked[oldest])
			oldest = i;
	}
	indexes[oldest].Build(table);
	asked[oldest] = clock;
	return indexes[oldest].Find(key);
}

}
