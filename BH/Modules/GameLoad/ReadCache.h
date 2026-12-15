#pragma once
#include <cstddef>
#include <list>
#include <string>
#include <unordered_map>

/*
 * What the game's reads of its archives gave, kept so that the same read gives
 * it again without the archive.
 *
 * The game reads its files again for every game it starts, the same parts of
 * the same files, and each read is a round trip to Storm's reading thread and
 * a decompression however little is asked for. A read is told from another by
 * its file, the archive that file is in, and the part of it that was asked
 * for; what is kept is what the read gave, so a file read a part at a time is
 * held a part at a time and never in full.
 *
 * Holds up to a number of bytes, and lets go of what was asked for longest ago
 * to stay under it.
 *
 * Pure. Not safe to share between threads without a lock.
 */
namespace ReadCache {

struct Key {
	std::string file;			// its name as the game opened it
	std::string archive;		// the name of the archive it is in
	unsigned int size;			// of the whole file
	unsigned int offset;		// where in the file the read started
	unsigned int count;			// how much was asked for

	bool operator==(const Key& other) const {
		return archive == other.archive && size == other.size && offset == other.offset
			&& count == other.count && file == other.file;
	}
};

struct KeyHash {
	size_t operator()(const Key& key) const;
};

class Store {
public:
	explicit Store(size_t capacity) : capacity(capacity), held(0) {}

	// What a read gave when it was last made, or NULL. Good until the store is
	// next changed.
	const std::string* Find(const Key& key);

	// Keeps what a read gave. A read too large to hold is not kept.
	void Keep(const Key& key, const void* bytes, size_t length);

	// Changes how many bytes it holds up to, letting go of what was asked for
	// longest ago to get under a smaller number.
	void Resize(size_t bytes);

	void Clear();

	size_t Bytes() const { return held; }
	size_t Reads() const { return reads.size(); }

private:
	struct Read {
		Key key;
		std::string bytes;
	};

	// What a read costs to hold, beside what it gave.
	static size_t Cost(const Read& read);

	void LetGoDownTo(size_t bytes);

	size_t capacity;
	size_t held;
	std::list<Read> reads;		// the most recently asked for first
	std::unordered_map<Key, std::list<Read>::iterator, KeyHash> found;
};

}
