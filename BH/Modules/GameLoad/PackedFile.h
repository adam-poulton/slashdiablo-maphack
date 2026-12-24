#pragma once
#include <cstdint>
#include <functional>
#include <vector>

/*
 * Reads a file out of an archive of the game's a block at a time, from where
 * the archive says it is and how it is packed.
 *
 * An archive cuts each of its files into blocks and packs every one apart from
 * the others, so that a part of a file can be had without what comes before.
 *
 * Pure.
 */
namespace PackedFile {

// What an archive says of one of its files.
struct Entry {
	uint32_t position;		// of its first byte in the archive
	uint32_t packed;		// how much it takes there
	uint32_t size;			// how much it holds
	uint32_t flags;
	uint32_t block;			// how much each block but the last holds
};

// Reads exactly so much of the archive, or says that it cannot.
typedef std::function<bool(uint32_t position, void* out, uint32_t length)> Source;

// Whether a file is kept in a way that is read here. An encrypted one is not,
// nor one that is a single block however large.
bool CanRead(const Entry& entry);

uint32_t Blocks(const Entry& entry);
uint32_t BlockSize(const Entry& entry, uint32_t index);

// Reads so many blocks from one on, which have to be blocks the file has. False
// where the archive cannot be read, or holds one packed in a way that is not
// known here, with nothing of use in out.
bool ReadBlocks(const Entry& entry, const Source& source, uint32_t first, uint32_t count,
	std::vector<uint8_t>& out);

}
