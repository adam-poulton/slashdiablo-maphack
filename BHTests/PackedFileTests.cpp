#include "doctest.h"
#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>
#include "Modules/GameLoad/Explode.h"
#include "Modules/GameLoad/PackedFile.h"

/*
 * Files read out of an archive by the block, from archives made here. What is
 * packed in them was packed by StormLib.
 */

using namespace PackedFile;

typedef std::vector<uint8_t> Bytes;

namespace {

const uint32_t Exists = 0x80000000;
const uint32_t Imploded = 0x00000100;
const uint32_t Compressed = 0x00000200;

const uint32_t BlockSize = 512;

// Text that repeats itself with a difference each time, 1080 bytes of it.
std::string Text() {
	std::string text;
	for (int i = 0; i < 40; i++) {
		text += "Stay a while and listen. ";
		text += (char)('a' + i % 26);
		text += (char)(i * 37);
	}
	return text;
}

// The text in one, and cut into blocks of 512.
const Bytes Whole = {
	0x00, 0x04, 0xA6, 0xD0, 0x09, 0x93, 0x07, 0x44, 0x18, 0x10, 0x77, 0xD0, 0xA4, 0x61,
	0x53, 0xB6, 0x3D, 0x37, 0x64, 0x40, 0xB0, 0x49, 0x33, 0x87, 0x4E, 0x19, 0x37, 0x2E,
	0x5B, 0x03, 0x08, 0x47, 0x2B, 0x31, 0x25, 0xE1, 0x68, 0x35, 0x46, 0x29, 0x1C, 0xAD,
	0xC8, 0xBC, 0x85, 0xA3, 0x55, 0x19, 0xCA, 0x70, 0xB4, 0x32, 0x93, 0x1B, 0x8E, 0x56,
	0x67, 0xBC, 0xC3, 0xD1, 0x0A, 0xCD, 0x40, 0x38, 0x5A, 0xA5, 0x41, 0x09, 0x47, 0x2B,
	0x35, 0x4D, 0xE1, 0x68, 0xB5, 0x46, 0x2E, 0x1C, 0xAD, 0xD8, 0x5C, 0x86, 0xA3, 0x55,
	0x1B, 0xDE, 0x70, 0xB4, 0x72, 0x13, 0x1E, 0x8E, 0x56, 0x6F, 0x0C, 0xC2, 0xD1, 0x0A,
	0xCE, 0x4A, 0x38, 0x5A, 0xC5, 0x81, 0x0A, 0x47, 0x2B, 0x39, 0x75, 0xE1, 0x68, 0x35,
	0x47, 0x33, 0x1C, 0xAD, 0xE8, 0xFC, 0x86, 0xA3, 0x55, 0x1D, 0xF2, 0x70, 0xB4, 0xB2,
	0x93, 0x10, 0x8E, 0x56, 0x77, 0x5C, 0xC2, 0xD1, 0x0A, 0xCF, 0x54, 0x38, 0x5A, 0xE5,
	0xC1, 0x0B, 0x47, 0x2B, 0x3D, 0x9D, 0x61, 0xC1, 0x34, 0xE1, 0xB0, 0x60, 0xDA, 0x79,
	0x58, 0x30, 0x8D, 0x21, 0x2C, 0x98, 0x16, 0x13, 0x16, 0x4C, 0xB3, 0x0A, 0x0B, 0xA6,
	0xED, 0x85, 0x05, 0xD3, 0x40, 0xC3, 0x82, 0x69, 0xC5, 0x61, 0xC1, 0x34, 0xF5, 0xB0,
	0x60, 0xDA, 0x43, 0x58, 0x30, 0x8D, 0x26, 0x2C, 0x98, 0x96, 0x15, 0x16, 0x4C, 0xF3,
	0x0B, 0x0B, 0xA6, 0x8D, 0x06, 0xFC, 0x03,
};
const std::vector<Bytes> TextBlocks = { {
	0x00, 0x04, 0xA6, 0xD0, 0x09, 0x93, 0x07, 0x44, 0x18, 0x10, 0x77, 0xD0, 0xA4, 0x61,
	0x53, 0xB6, 0x3D, 0x37, 0x64, 0x40, 0xB0, 0x49, 0x33, 0x87, 0x4E, 0x19, 0x37, 0x2E,
	0x5B, 0x03, 0x08, 0x47, 0x2B, 0x31, 0x25, 0xE1, 0x68, 0x35, 0x46, 0x29, 0x1C, 0xAD,
	0xC8, 0xBC, 0x85, 0xA3, 0x55, 0x19, 0xCA, 0x70, 0xB4, 0x32, 0x93, 0x1B, 0x8E, 0x56,
	0x67, 0xBC, 0xC3, 0xD1, 0x0A, 0xCD, 0x40, 0x38, 0x5A, 0xA5, 0x41, 0x09, 0x47, 0x2B,
	0x35, 0x4D, 0xE1, 0x68, 0xB5, 0x46, 0x2E, 0x1C, 0xAD, 0xD8, 0x5C, 0x86, 0xA3, 0x55,
	0x1B, 0xDE, 0x70, 0xB4, 0x72, 0x13, 0x1E, 0x8E, 0x56, 0x6F, 0x0C, 0xC2, 0xD1, 0x0A,
	0xCE, 0x4A, 0x38, 0x5A, 0xC5, 0x81, 0x0A, 0x47, 0x2B, 0x39, 0x75, 0xE1, 0x68, 0x35,
	0x17, 0xF0, 0x0F,
}, {
	0x00, 0x04, 0x34, 0x4D, 0xA1, 0x13, 0x26, 0x0F, 0x88, 0x30, 0x20, 0xEE, 0xA0, 0x49,
	0xC3, 0xA6, 0x6C, 0x7B, 0x6E, 0xC8, 0x80, 0x60, 0x93, 0x66, 0x0E, 0x9D, 0x32, 0x6E,
	0x5C, 0x80, 0xA0, 0xF3, 0x1B, 0x8E, 0x56, 0x75, 0xC8, 0xC3, 0xD1, 0xCA, 0x4E, 0x42,
	0x38, 0x5A, 0xDD, 0x71, 0x09, 0x47, 0x2B, 0x3C, 0x53, 0xE1, 0x68, 0x95, 0x07, 0x2F,
	0x1C, 0xAD, 0xF4, 0x74, 0x86, 0xA3, 0x55, 0x18, 0xE1, 0x70, 0xB4, 0x12, 0x73, 0x1E,
	0x8E, 0x56, 0x63, 0x18, 0xC2, 0xD1, 0x8A, 0x4C, 0x4C, 0x38, 0x5A, 0x95, 0xB1, 0x0A,
	0x47, 0x2B, 0x33, 0x7B, 0xE1, 0x68, 0x75, 0x06, 0x34, 0x1C, 0xAD, 0xD0, 0x14, 0x87,
	0xA3, 0x55, 0x1A, 0xF5, 0x70, 0xB4, 0x52, 0xF3, 0x10, 0x8E, 0x56, 0x6B, 0x68, 0xC2,
	0xD1, 0x1A, 0xF0, 0x0F,
}, {
	0x00, 0x04, 0xD8, 0x64, 0x99, 0x42, 0x27, 0x4C, 0x1E, 0x10, 0x61, 0x40, 0xDC, 0x41,
	0x93, 0x86, 0x4D, 0xD9, 0xF6, 0xDC, 0x90, 0x01, 0xC1, 0x26, 0xCD, 0x1C, 0x3A, 0x65,
	0xDC, 0xB8, 0x00, 0xD1, 0xC6, 0x2F, 0x1C, 0xAD, 0xDC, 0x8C, 0x06, 0xFC, 0x03,
} };

std::string String(const Bytes& bytes) {
	return std::string(bytes.begin(), bytes.end());
}

// An archive with one file in it, some way in.
struct Archive {
	Bytes bytes;
	Entry entry;
	int reads;

	Archive(const std::vector<Bytes>& blocks, uint32_t size, uint32_t flags) : bytes(100, 0xEE),
			reads(0) {
		const bool packed = (flags & (Imploded | Compressed)) != 0;
		entry.position = (uint32_t)bytes.size();
		entry.size = size;
		entry.flags = Exists | flags;
		entry.block = BlockSize;
		uint32_t start = packed ? (uint32_t)(blocks.size() + 1) * 4 : 0;
		if (packed)
			Add(start);
		for (const Bytes& block : blocks) {
			start += (uint32_t)block.size();
			if (packed)
				Add(start);
		}
		for (const Bytes& block : blocks)
			bytes.insert(bytes.end(), block.begin(), block.end());
		entry.packed = (uint32_t)bytes.size() - entry.position;
		bytes.insert(bytes.end(), 100, 0xEE);
	}

	void Add(uint32_t value) {
		bytes.insert(bytes.end(), (const uint8_t*)&value, (const uint8_t*)&value + 4);
	}

	void SetStart(uint32_t index, uint32_t value) {
		memcpy(&bytes[entry.position + index * 4], &value, 4);
	}

	bool Read(uint32_t first, uint32_t count, Bytes& out) {
		return ReadBlocks(entry, [this](uint32_t position, void* to, uint32_t length) {
			reads++;
			if (position > bytes.size() || length > bytes.size() - position)
				return false;
			memcpy(to, bytes.data() + position, length);
			return true;
		}, first, count, out);
	}
};

std::vector<Bytes> WithMethod(uint8_t method) {
	std::vector<Bytes> blocks = TextBlocks;
	for (Bytes& block : blocks)
		block.insert(block.begin(), method);
	return blocks;
}

// Every run of blocks the file has, against the same part of the text.
void CheckEveryPart(Archive& archive) {
	const std::string text = Text();
	REQUIRE(Blocks(archive.entry) == 3);
	for (uint32_t first = 0; first < 3; first++) {
		for (uint32_t count = 1; first + count <= 3; count++) {
			Bytes out;
			REQUIRE(archive.Read(first, count, out));
			CHECK(String(out) == text.substr(first * BlockSize, count * BlockSize));
		}
	}
}

}  // namespace

TEST_CASE("Packed data gives what was packed") {
	const Bytes known = { 0x00, 0x04, 0x82, 0x24, 0x25, 0x8F, 0x80, 0x7F };
	Bytes out(64);
	REQUIRE(Explode::Unpack(known.data(), known.size(), out.data(), out.size()) == 13);
	CHECK(std::string(out.begin(), out.begin() + 13) == "AIAIAIAIAIAIA");

	const std::string text = Text();
	REQUIRE(text.size() == 1080);
	out.assign(text.size(), 0);
	REQUIRE(Explode::Unpack(Whole.data(), Whole.size(), out.data(), out.size()) == 1080);
	CHECK(String(out) == text);
	// With more room than it fills, it ends where the data says it does.
	out.assign(4096, 0);
	REQUIRE(Explode::Unpack(Whole.data(), Whole.size(), out.data(), out.size()) == 1080);
	CHECK(std::string(out.begin(), out.begin() + 1080) == text);
}

TEST_CASE("Packed data that is cut short or wrong is refused, and nothing is written past the room") {
	Bytes out(2048);
	for (size_t length = 0; length < Whole.size() - 1; length++)
		CHECK(Explode::Unpack(Whole.data(), length, out.data(), out.size()) == -1);

	Bytes wrong = Whole;
	wrong[0] = 2;		// no such kind of literal
	CHECK(Explode::Unpack(wrong.data(), wrong.size(), out.data(), out.size()) == -1);
	wrong = Whole;
	wrong[1] = 7;		// no such reach
	CHECK(Explode::Unpack(wrong.data(), wrong.size(), out.data(), out.size()) == -1);

	std::mt19937 random(1);
	for (int i = 0; i < 20000; i++) {
		Bytes bytes = Whole;
		bytes[0] = random() % 2;
		bytes[1] = 4 + random() % 3;
		for (int changes = 1 + random() % 40; changes > 0; changes--)
			bytes[2 + random() % (bytes.size() - 2)] = (uint8_t)random();
		const size_t room = random() % 1200;
		out.assign(room + 64, 0xCD);
		const int given = Explode::Unpack(bytes.data(), bytes.size(), out.data(), room);
		REQUIRE(given <= (int)room);
		for (size_t at = room; at < out.size(); at++)
			REQUIRE(out[at] == 0xCD);
	}
}

TEST_CASE("Any part of a packed file is read without the rest") {
	Archive compressed(WithMethod(0x08), 1080, Compressed);
	CheckEveryPart(compressed);
	Archive imploded(TextBlocks, 1080, Imploded);
	CheckEveryPart(imploded);

	compressed.reads = 0;
	Bytes out;
	REQUIRE(compressed.Read(1, 2, out));
	CHECK(compressed.reads == 2);
}

TEST_CASE("A block packing did not make smaller is kept as it is") {
	const std::string text = Text();
	std::vector<Bytes> blocks = WithMethod(0x08);
	blocks[1].assign(text.begin() + 512, text.begin() + 1024);
	blocks[2].assign(text.begin() + 1024, text.end());
	Archive archive(blocks, 1080, Compressed);
	CheckEveryPart(archive);
}

TEST_CASE("A file that is not packed is read as it is") {
	const std::string text = Text();
	Archive archive({ Bytes(text.begin(), text.end()) }, 1080, 0);
	CheckEveryPart(archive);
	archive.reads = 0;
	Bytes out;
	REQUIRE(archive.Read(0, 3, out));
	CHECK(archive.reads == 1);
}

TEST_CASE("A file kept in a way that is not read here is said to be") {
	const Archive archive(WithMethod(0x08), 1080, Compressed);
	CHECK(CanRead(archive.entry));
	// Encrypted, in one block, with checksums, a patch to another file, both
	// ways at once, and a file that has been taken out.
	for (uint32_t flags : { 0x80010200u, 0x80030200u, 0x81000200u, 0x84000200u, 0x80100200u,
			0x80000300u, 0x00000200u }) {
		Entry entry = archive.entry;
		entry.flags = flags;
		CHECK_FALSE(CanRead(entry));
	}
	Entry entry = archive.entry;
	entry.size = 0;
	CHECK_FALSE(CanRead(entry));
	entry = archive.entry;
	entry.block = 0;
	CHECK_FALSE(CanRead(entry));
	entry = archive.entry;
	entry.flags = Exists;		// not packed, yet of another size than it takes
	CHECK_FALSE(CanRead(entry));

	Bytes out;
	Archive other(WithMethod(0x02), 1080, Compressed);
	CHECK_FALSE(other.Read(0, 1, out));
}

TEST_CASE("Blocks a file does not have, and an archive that is wrong, are refused") {
	Bytes out;
	Archive archive(WithMethod(0x08), 1080, Compressed);
	CHECK_FALSE(archive.Read(3, 1, out));
	CHECK_FALSE(archive.Read(0, 4, out));
	CHECK_FALSE(archive.Read(2, 0xFFFFFFFF, out));
	CHECK_FALSE(archive.Read(0, 0, out));

	Archive backwards = archive;
	backwards.SetStart(1, 4);
	CHECK_FALSE(backwards.Read(0, 1, out));
	Archive large = archive;
	large.SetStart(1, 5000);
	CHECK_FALSE(large.Read(0, 1, out));
	Archive past = archive;
	past.SetStart(3, past.entry.packed + 1);
	CHECK_FALSE(past.Read(2, 1, out));
	CHECK(past.Read(0, 1, out));

	Archive cut = archive;
	cut.bytes.resize(cut.entry.position + 20);
	CHECK_FALSE(cut.Read(0, 1, out));
	cut.bytes.resize(cut.entry.position + 2);
	CHECK_FALSE(cut.Read(0, 1, out));
}
