#include "ReadCache.h"
#include <functional>

namespace ReadCache {

namespace {

// The list node, the map's entry and the two heap blocks behind them.
const size_t Overhead = 160;

void Mix(size_t& hash, size_t value) {
	hash ^= value + 0x9E3779B9 + (hash << 6) + (hash >> 2);
}

}  // namespace

size_t KeyHash::operator()(const Key& key) const {
	size_t hash = std::hash<std::string>()(key.file);
	Mix(hash, std::hash<std::string>()(key.archive));
	Mix(hash, key.size);
	Mix(hash, key.offset);
	Mix(hash, key.count);
	return hash;
}

size_t Store::Cost(const Read& read) {
	return read.bytes.length() + read.key.file.length() + read.key.archive.length() + Overhead;
}

const std::string* Store::Find(const Key& key) {
	auto at = found.find(key);
	if (at == found.end())
		return NULL;
	reads.splice(reads.begin(), reads, at->second);
	return &at->second->bytes;
}

void Store::Keep(const Key& key, const void* bytes, size_t length) {
	auto at = found.find(key);
	if (at != found.end()) {
		held -= Cost(*at->second);
		reads.erase(at->second);
		found.erase(at);
	}

	Read read;
	read.key = key;
	read.bytes.assign((const char*)bytes, length);
	const size_t cost = Cost(read);
	if (cost > capacity)
		return;

	LetGoDownTo(capacity - cost);
	reads.push_front(std::move(read));
	found[key] = reads.begin();
	held += cost;
}

void Store::Resize(size_t bytes) {
	capacity = bytes;
	LetGoDownTo(capacity);
}

void Store::LetGoDownTo(size_t bytes) {
	while (held > bytes) {
		held -= Cost(reads.back());
		found.erase(reads.back().key);
		reads.pop_back();
	}
}

void Store::Clear() {
	found.clear();
	reads.clear();
	held = 0;
}

}
