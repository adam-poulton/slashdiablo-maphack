#include "doctest.h"
#include <cstring>
#include <string>
#include <vector>
#include "Drawing/Atoms/MapScene/MapTiles.h"

/*
 * How a piece of a map is put together out of the files that say where its tiles go
 * and what they look like.
 *
 * The files are written here a byte at a time, with tiles of one block.
 */

using namespace Drawing::MapTiles;

namespace {

typedef std::vector<uint8_t> Bytes;

template <class Number> void Put(Bytes& bytes, size_t at, Number value) {
	memcpy(&bytes[at], &value, sizeof(value));
}

struct Block {
	int orientation, main, sub;
	int16_t x, y;
	int16_t format;			// 1 for a diamond
	Bytes data;
};

Bytes MakeTiles(const std::vector<Block>& tiles) {
	const size_t headers = 276, header = 96, block = 20;
	Bytes file(headers + tiles.size() * header, 0);
	Put<int32_t>(file, 0, 7);
	Put<int32_t>(file, 4, 6);
	Put<int32_t>(file, 268, (int32_t)tiles.size());
	Put<int32_t>(file, 272, (int32_t)headers);
	for (size_t i = 0; i < tiles.size(); i++) {
		const size_t at = headers + i * header, blocks = file.size();
		Put<int32_t>(file, at + 20, tiles[i].orientation);
		Put<int32_t>(file, at + 24, tiles[i].main);
		Put<int32_t>(file, at + 28, tiles[i].sub);
		Put<int32_t>(file, at + 72, (int32_t)blocks);
		Put<int32_t>(file, at + 80, 1);
		file.resize(blocks + block, 0);
		Put<int16_t>(file, blocks, tiles[i].x);
		Put<int16_t>(file, blocks + 2, tiles[i].y);
		Put<int16_t>(file, blocks + 8, tiles[i].format);
		Put<int32_t>(file, blocks + 10, (int32_t)tiles[i].data.size());
		Put<int32_t>(file, blocks + 16, (int32_t)block);
		file.insert(file.end(), tiles[i].data.begin(), tiles[i].data.end());
	}
	return file;
}

// A place in a map: nothing where there is no number.
struct Cell {
	bool any;
	int main, sub;
	bool hidden;
};

// A map two tiles wide and one tall, with one layer of walls facing as said and one
// of floors.
Bytes MakeMap(const Cell (&walls)[2], int facing, const Cell (&floors)[2]) {
	Bytes map;
	auto number = [&](int32_t value) {
		map.resize(map.size() + 4);
		Put(map, map.size() - 4, value);
	};
	auto cell = [&](const Cell& each) {
		map.push_back(each.any ? 1 : 0);
		map.push_back((uint8_t)each.sub);
		map.push_back((uint8_t)((each.main & 15) << 4));
		map.push_back((uint8_t)((each.main >> 4) | (each.hidden ? 0x80 : 0)));
	};
	number(18);			// version
	number(1);			// width and height, less one
	number(0);
	number(3);			// act
	number(0);
	number(1);			// one file named
	map.insert(map.end(), { 'a', 0 });
	number(1);			// layers of walls, and of floors
	number(1);
	for (const Cell& each : walls)
		cell(each);
	for (int i = 0; i < 2; i++)
		number(facing);
	for (const Cell& each : floors)
		cell(each);
	return map;
}

const Cell None = { false, 0, 0, false };

uint8_t At(const Scene& scene, int x, int y) {
	return scene.Paint(x, y, 1, 1)[0];
}

}  // namespace

TEST_CASE("A diamond is wide across its middle and has no corners") {
	TileSet tiles;
	REQUIRE(tiles.Add(MakeTiles({ { 0, 2, 5, 10, 20, 1, Bytes(256, 7) } })));
	const Tile* tile = tiles.Find(0, 2, 5);
	REQUIRE(tile);
	CHECK(tile->box.left == 10);
	CHECK(tile->box.top == 20);
	CHECK(tile->box.Width() == 32);
	CHECK(tile->box.Height() == 15);
	CHECK(tile->pixels[0] == 0);
	CHECK(tile->pixels[14] == 7);
	CHECK(tile->pixels[7 * 32] == 7);
	CHECK_FALSE(tiles.Find(0, 2, 6));
}

TEST_CASE("Runs skip what is clear, line after line") {
	TileSet tiles;
	REQUIRE(tiles.Add(MakeTiles({ { 1, 0, 0, 0, -32, 0, { 1, 2, 8, 9, 0, 0, 0, 1, 5 } } })));
	const Tile* tile = tiles.Find(1, 0, 0);
	REQUIRE(tile);
	CHECK(tile->box.Width() == 3);
	CHECK(tile->box.Height() == 2);
	CHECK(tile->box.top == -32);
	CHECK(tile->pixels == Bytes({ 0, 8, 9, 5, 0, 0 }));
}

TEST_CASE("Each tile goes a step right and down along its row, and walls stand over the ground") {
	Scene scene;
	const Cell walls[] = { { true, 3, 0, false }, None };
	const Cell floors[] = { { true, 1, 0, false }, { true, 20, 4, false } };
	REQUIRE(scene.Lay(MakeMap(walls, 1, floors), { MakeTiles({
		{ 0, 1, 0, 0, 0, 0, { 0, 2, 11, 12 } },
		{ 0, 20, 4, 0, 0, 0, { 0, 1, 13 } },
		{ 1, 3, 0, 1, -80, 0, { 0, 1, 99 } },
	}) }));
	CHECK(At(scene, 0, 0) == 11);
	CHECK(At(scene, 1, 0) == 99);
	CHECK(At(scene, StepX, StepY) == 13);
	CHECK(At(scene, 5, 5) == 0);
	CHECK(scene.Paint(-1, 0, 3, 1) == Bytes({ 0, 11, 99 }));
}

TEST_CASE("What a map hides, and its ways in and out, are not drawn") {
	const Bytes tiles = MakeTiles({
		{ 0, 1, 0, 0, 0, 0, { 0, 1, 11 } }, { 10, 3, 0, 0, -80, 0, { 0, 1, 99 } } });
	const Cell walls[] = { { true, 3, 0, false }, None };
	const Cell hidden[] = { { true, 1, 0, true }, { true, 1, 0, false } };
	Scene scene;
	REQUIRE(scene.Lay(MakeMap(walls, 10, hidden), { tiles }));
	CHECK(At(scene, 0, 0) == 0);
	CHECK(At(scene, StepX, StepY) == 11);
}

TEST_CASE("A file cut short anywhere is refused or read as far as it goes") {
	const Cell walls[] = { None, None };
	const Cell floors[] = { { true, 1, 0, false }, { true, 1, 0, false } };
	const Bytes map = MakeMap(walls, 1, floors);
	const Bytes tiles = MakeTiles({ { 0, 1, 0, 0, 0, 1, Bytes(256, 7) } });
	for (size_t length = 0; length < map.size(); length++) {
		Scene scene;
		CHECK_FALSE(scene.Lay(Bytes(map.begin(), map.begin() + length), { tiles }));
	}
	for (size_t length = 0; length < tiles.size(); length++) {
		Scene scene;
		scene.Lay(map, { Bytes(tiles.begin(), tiles.begin() + length) });
	}
	Scene scene;
	CHECK(scene.Lay(map, { tiles }));
	CHECK_FALSE(scene.Lay(map, { Bytes() }));
}

TEST_CASE("A colour is matched to the nearest there is, and clear stays clear") {
	Bytes from(768, 0), to(768, 0);
	from[3] = 100;						// the second colour, and black after it
	to[3 * 9] = 90;
	to[3 * 20 + 1] = 90;
	const Bytes nearest = MatchPalette(from, to);
	REQUIRE(nearest.size() == 256);
	CHECK(nearest[0] == 0);
	CHECK(nearest[1] == 9);
	CHECK(nearest[2] != 0);
	CHECK(MatchPalette(Bytes(), to) == Bytes(256, 0));
}
