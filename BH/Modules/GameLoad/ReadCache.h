#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <unordered_map>
#include <vector>

/*
 * What has been read of the game's archives, kept so that the game is given it
 * from memory.
 *
 * Files are kept by the block, as the archives hold them, so that whatever part
 * of a file is asked for can be given once the blocks it lies in are here,
 * whoever read those and why.
 *
 * Holds up to a number of bytes, and lets go of the blocks used longest ago to
 * stay under it.
 *
 * Pure. Not safe to share between threads without a lock.
 */
namespace ReadCache {

// A file by where it is, which no other file is and no name can be mistaken for.
struct File {
	uint32_t archive;		// a number each archive is given
	uint32_t position;		// of its first byte in the archive
	uint32_t size;			// how much it holds
	uint32_t block;			// how much each of its blocks but the last holds
};

class Store {
public:
	explicit Store(size_t capacity) : capacity(capacity), held(0) {}

	// Gives a part of a file, which has to be one the file has. False, with out
	// left as it was, unless all of it is held.
	bool Read(const File& file, uint32_t offset, uint32_t count, void* out);

	bool Holds(const File& file, uint32_t index) const;

	// Keeps blocks of a file that follow on from one another, from their bytes.
	// One held already is used by this as it would be by a read of it. Where there
	// is no memory for them the store is good only to be cleared.
	void Keep(const File& file, uint32_t first, const std::vector<uint8_t>& bytes);

	void Clear();

	size_t Bytes() const { return held; }
	size_t Blocks() const { return blocks.size(); }

private:
	struct Key {
		uint32_t archive;
		uint32_t position;
		uint32_t index;

		bool operator==(const Key& other) const {
			return archive == other.archive && position == other.position && index == other.index;
		}
	};

	struct KeyHash {
		size_t operator()(const Key& key) const;
	};

	struct Block {
		Key key;
		std::vector<uint8_t> bytes;
	};

	static Key KeyOf(const File& file, uint32_t index);

	// What a block costs to hold, beside its bytes.
	static size_t Cost(size_t bytes);

	void LetGoDownTo(size_t bytes);

	size_t capacity;
	size_t held;
	std::list<Block> blocks;		// the most recently used first
	std::unordered_map<Key, std::list<Block>::iterator, KeyHash> found;
};

}
