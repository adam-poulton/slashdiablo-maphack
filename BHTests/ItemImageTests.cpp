#include "doctest.h"
#include "Drawing/Atoms/ItemImage/CellColors.h"
#include "Drawing/Atoms/ItemImage/CellPlace.h"
#include "Drawing/Atoms/ItemImage/CellSize.h"
#include <cstring>
#include <vector>

/*
 * What is taken for a picture of an item, and where it is drawn. The game ends
 * itself over a .dc6 it does not like, so one it would not like must never be
 * handed to it.
 */

namespace {
	void Put(std::vector<uint8_t>& file, size_t at, uint32_t value) {
		memcpy(&file[at], &value, sizeof(value));
	}

	// A .dc6 of one cell, 56 by 84 as a body armour's is, with 10 bytes of pixels.
	std::vector<uint8_t> Picture() {
		std::vector<uint8_t> file(0x1C + 0x20 + 10 + 3);
		Put(file, 0x00, 6);
		Put(file, 0x04, 1);
		Put(file, 0x10, 1);
		Put(file, 0x14, 1);
		Put(file, 0x18, 0x1C);
		Put(file, 0x1C + 0x04, 56);
		Put(file, 0x1C + 0x08, 84);
		Put(file, 0x1C + 0x1C, 10);
		return file;
	}

	struct Lines {
		int first, last;
	};

	// The lines of the screen each renderer covers, worked out as its own code does
	// for a cell that is on the screen.
	Lines Covered(const Drawing::CellPlace& place, int height, bool glide) {
		const int top = glide ? place.clipTop + 2 : place.clipTop;
		const int under = place.y > place.clipBottom ? place.y - place.clipBottom - 1 : 0;
		const int lines = place.y - height >= top ? height - under :
			place.y - under - top + 1;
		const int last = place.y - under - (glide ? 1 : 0);
		return { last - lines + 1, last };
	}

	bool Taken(const std::vector<uint8_t>& file) {
		unsigned int width, height;
		return Drawing::ReadCellSize(file.data(), file.size(), width, height);
	}
}

TEST_CASE("a picture's size is its first cell's") {
	std::vector<uint8_t> file = Picture();
	unsigned int width = 0, height = 0;
	REQUIRE(Drawing::ReadCellSize(file.data(), file.size(), width, height));
	CHECK(width == 56);
	CHECK(height == 84);
}

TEST_CASE("a file the game would end over is not taken for a picture") {
	std::vector<uint8_t> version = Picture(), flag = Picture(), done = Picture();
	Put(version, 0x00, 5);
	Put(flag, 0x04, 0);
	Put(done, 0x04, 3);
	CHECK_FALSE(Taken(version));
	CHECK_FALSE(Taken(flag));
	CHECK_FALSE(Taken(done));
	CHECK_FALSE(Taken(std::vector<uint8_t>()));
}

TEST_CASE("a file that points outside itself is not taken for a picture") {
	std::vector<uint8_t> none = Picture(), many = Picture(), far = Picture(), far2 = Picture(),
		longer = Picture(), cut = Picture();
	Put(none, 0x14, 0);
	Put(many, 0x14, 0xFFFFFFFF);
	Put(far, 0x18, 0xFFFFFFF0);
	Put(far2, 0x18, (uint32_t)far2.size() - 4);
	Put(longer, 0x1C + 0x1C, 4000);
	cut.resize(0x1C + 0x20 + 4);
	CHECK_FALSE(Taken(none));
	CHECK_FALSE(Taken(many));
	CHECK_FALSE(Taken(far));
	CHECK_FALSE(Taken(far2));
	CHECK_FALSE(Taken(longer));
	CHECK_FALSE(Taken(cut));
}

TEST_CASE("a picture is colored through a table, and only its pixels are") {
	std::vector<uint8_t> file = Picture();
	// Three pixels, four clear ones, the end of the line, then two pixels.
	const uint8_t drawn[10] = { 3, 10, 20, 30, 0x84, 0x80, 2, 3, 0x84, 0x80 };
	memcpy(&file[0x1C + 0x20], drawn, sizeof(drawn));
	std::vector<uint8_t> colored = file;
	uint8_t colors[256];
	for (int i = 0; i < 256; i++)
		colors[i] = (uint8_t)(i + 1);
	Drawing::ColorCells(colored.data(), colors);

	const uint8_t expected[10] = { 3, 11, 21, 31, 0x84, 0x80, 2, 4, 0x85, 0x80 };
	CHECK(memcmp(&colored[0x1C + 0x20], expected, sizeof(expected)) == 0);
	memcpy(&colored[0x1C + 0x20], drawn, sizeof(drawn));
	CHECK(colored == file);
}

TEST_CASE("a run of pixels longer than its picture stops at the picture's end") {
	std::vector<uint8_t> file = Picture();
	file[0x1C + 0x20] = 0x7F;
	uint8_t colors[256];
	memset(colors, 9, sizeof(colors));
	Drawing::ColorCells(file.data(), colors);
	CHECK(file[0x1C + 0x20 + 9] == 9);
	CHECK(file[0x1C + 0x20 + 10] == 0);
}

TEST_CASE("the lines asked for are the lines drawn, in either renderer") {
	const int y = 65, height = 112;
	for (bool glide : { true, false }) {
		for (int first = 0; first < height; first += 14) {
			for (int lines = 14; first + lines <= height; lines += 14) {
				CAPTURE(glide);
				CAPTURE(first);
				CAPTURE(lines);
				Lines drawn = Covered(Drawing::PlaceCell(y, height, first, lines, glide),
					height, glide);
				CHECK(drawn.first == y + first);
				CHECK(drawn.last == y + first + lines - 1);
			}
		}
	}
}
