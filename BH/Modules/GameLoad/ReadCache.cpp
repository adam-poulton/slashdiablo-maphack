#include "ReadCache.h"
#include <algorithm>
#include <cstring>

namespace ReadCache {

namespace {

// The list node, the map's entry and the heap blocks behind them.
const size_t Overhead = 96;

}  // namespace

size_t Store::KeyHash::operator()(const Key& key) const {
	uint32_t hash = key.position * 0x9E3779B1u;
	hash = (hash ^ key.index ^ key.archive << 20) * 0x85EBCA77u;
	return hash ^ hash >> 15;
}

Store::Key Store::KeyOf(const File& file, uint32_t index) {
	Key key = { file.archive, file.position, index };
	return key;
}

size_t Store::Cost(size_t bytes) {
	return bytes + Overhead;
}

bool Store::Holds(const File& file, uint32_t index) const {
	return found.count(KeyOf(file, index)) != 0;
}

bool Store::Read(const File& file, uint32_t offset, uint32_t count, void* out) {
	if (!count)
		return true;
	const uint32_t first = offset / file.block;
	const uint32_t last = (offset + count - 1) / file.block;
	for (uint32_t index = first; index <= last; index++)
		if (!Holds(file, index))
			return false;

	uint8_t* to = (uint8_t*)out;
	uint32_t from = offset - first * file.block;
	for (uint32_t index = first; index <= last; index++, from = 0) {
		std::list<Block>::iterator block = found.find(KeyOf(file, index))->second;
		blocks.splice(blocks.begin(), blocks, block);
		const uint32_t given = (std::min)((uint32_t)block->bytes.size() - from, count);
		memcpy(to, block->bytes.data() + from, given);
		to += given;
		count -= given;
	}
	return true;
}

void Store::Keep(const File& file, uint32_t first, const std::vector<uint8_t>& bytes) {
	uint32_t index = first;
	for (size_t at = 0; at < bytes.size(); at += file.block, index++) {
		auto kept = found.find(KeyOf(file, index));
		if (kept != found.end()) {
			blocks.splice(blocks.begin(), blocks, kept->second);
			continue;
		}
		const size_t size = (std::min)((size_t)file.block, bytes.size() - at);
		const size_t cost = Cost(size);
		if (cost > capacity)
			return;
		LetGoDownTo(capacity - cost);
		Block block;
		block.key = KeyOf(file, index);
		block.bytes.assign(bytes.begin() + at, bytes.begin() + at + size);
		blocks.push_front(std::move(block));
		found[blocks.front().key] = blocks.begin();
		held += cost;
	}
}

void Store::LetGoDownTo(size_t bytes) {
	while (held > bytes) {
		held -= Cost(blocks.back().bytes.size());
		found.erase(blocks.back().key);
		blocks.pop_back();
	}
}

void Store::Clear() {
	found.clear();
	blocks.clear();
	held = 0;
}

}
