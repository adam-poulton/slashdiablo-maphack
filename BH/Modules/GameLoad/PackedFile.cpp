#include "PackedFile.h"
#include <cstring>
#include "Explode.h"

namespace PackedFile {

namespace {

const uint32_t Imploded = 0x00000100;		// every packed block is
const uint32_t Compressed = 0x00000200;		// a packed block's first byte says how
const uint32_t Exists = 0x80000000;

const uint8_t MethodImplode = 0x08;

const uint32_t MostBlock = 1 << 20;

// Unpacks one block. One that packing would not have made smaller is kept as it is.
bool UnpackBlock(const Entry& entry, const uint8_t* packed, uint32_t length, uint8_t* out,
		uint32_t size) {
	if (length == size) {
		memcpy(out, packed, size);
		return true;
	}
	if (entry.flags & Compressed) {
		if (length == 0 || packed[0] != MethodImplode)
			return false;
		packed++;
		length--;
	}
	return Explode::Unpack(packed, length, out, size) == (int)size;
}

}  // namespace

bool CanRead(const Entry& entry) {
	const uint32_t packing = entry.flags & (Imploded | Compressed);
	return (entry.flags & Exists) && !(entry.flags & ~(Exists | Imploded | Compressed))
		&& packing != (Imploded | Compressed) && entry.size > 0
		&& entry.block > 0 && entry.block <= MostBlock
		&& (packing || entry.packed == entry.size);
}

uint32_t Blocks(const Entry& entry) {
	return entry.size / entry.block + (entry.size % entry.block ? 1 : 0);
}

uint32_t BlockSize(const Entry& entry, uint32_t index) {
	const uint32_t left = entry.size - index * entry.block;
	return left < entry.block ? left : entry.block;
}

bool ReadBlocks(const Entry& entry, const Source& source, uint32_t first, uint32_t count,
		std::vector<uint8_t>& out) {
	if (!CanRead(entry) || count == 0 || first >= Blocks(entry) || count > Blocks(entry) - first)
		return false;
	const uint32_t start = first * entry.block;
	const uint32_t size = (count - 1) * entry.block + BlockSize(entry, first + count - 1);
	out.resize(size);
	if (!(entry.flags & (Imploded | Compressed)))
		return source(entry.position + start, out.data(), size);

	// A packed file starts with where each of its blocks does, and where the
	// last ends, from the file's own start.
	std::vector<uint32_t> starts(count + 1);
	if (!source(entry.position + first * sizeof(uint32_t), starts.data(),
			(uint32_t)(starts.size() * sizeof(uint32_t))))
		return false;
	for (uint32_t i = 0; i < count; i++)
		if (starts[i] > starts[i + 1] || starts[i + 1] - starts[i] > BlockSize(entry, first + i))
			return false;
	if (starts[count] > entry.packed)
		return false;

	std::vector<uint8_t> packed(starts[count] - starts[0]);
	if (packed.empty() || !source(entry.position + starts[0], packed.data(), (uint32_t)packed.size()))
		return false;
	for (uint32_t i = 0; i < count; i++) {
		if (!UnpackBlock(entry, packed.data() + (starts[i] - starts[0]), starts[i + 1] - starts[i],
				out.data() + i * entry.block, BlockSize(entry, first + i)))
			return false;
	}
	return true;
}

}
