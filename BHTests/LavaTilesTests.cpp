#include "doctest.h"
#include <vector>
#include "D2Structs.h"
#include "Modules/Maphack/LavaTiles.h"

/*
 * Dark lava.
 *
 * The lava of Act 4 is the animated tiles of one file. Darkened, its brightest
 * yellows are one orange and everything else is one near black, which is what
 * the data patch this stands in for ships. Nothing else the game draws is
 * touched: not the rock in the same file, not another file's animated tiles,
 * and not a block whose bytes are not all pixels.
 */

using LavaTiles::Dark;
using LavaTiles::Darken;
using LavaTiles::IsLavaFile;

namespace {

const unsigned char Black = 225;
const unsigned char Ember = 98;

char LavaPath[] = "DATA\\GLOBAL\\TILES\\Act4/Lava/Floor.dt1";

// A tile of one block, as D2CMP leaves it once its blocks are read.
struct LoadedTile {
	std::vector<BYTE> pixels;
	DT1SubBlock block;
	TileContext tile;

	LoadedTile(char* file, bool animated, WORD format, std::vector<BYTE> bytes) : pixels(bytes) {
		memset(&block, 0, sizeof(block));
		block.wTileFormat = format;
		block.dwSubLength = (DWORD)pixels.size();
		block.pDataOffset = (DWORD*)pixels.data();

		memset(&tile, 0, sizeof(tile));
		tile.bAnimated = animated;
		tile.dwSubBlocks = 1;
		tile.pBlocks = &block;
		tile.szTileName = file;
	}
};

const WORD Isometric = 1;
const WORD RunLength = 0x2005;

}

TEST_CASE("the lava file is known by the end of its path") {
	CHECK(IsLavaFile("DATA\\GLOBAL\\TILES\\Act4/Lava/Floor.dt1"));
	CHECK(IsLavaFile("data\\global\\tiles\\act4\\lava\\floor.dt1"));
	CHECK(IsLavaFile("C:/Games/Diablo II/Data/Global/Tiles/ACT4/LAVA/FLOOR.DT1"));
}

TEST_CASE("no other tile file is the lava file") {
	CHECK_FALSE(IsLavaFile("DATA\\GLOBAL\\TILES\\Act4/Lava/Floornew.dt1"));
	CHECK_FALSE(IsLavaFile("DATA\\GLOBAL\\TILES\\Act4/Lava/Walls.dt1"));
	CHECK_FALSE(IsLavaFile("DATA\\GLOBAL\\TILES\\Act4/Diab/Floor.dt1"));
	CHECK_FALSE(IsLavaFile("DATA\\GLOBAL\\TILES\\Act1/Town/Floor.dt1"));
	CHECK_FALSE(IsLavaFile("Act4LavaFloor.dt1"));
	CHECK_FALSE(IsLavaFile("floor.dt1"));
	CHECK_FALSE(IsLavaFile(""));
	CHECK_FALSE(IsLavaFile(NULL));
}

TEST_CASE("the brightest of the lava glows and the rest of it is black") {
	for (int color : { 104, 111, 168, 237 })
		CHECK(Dark((unsigned char)color) == Ember);
	for (int color : { 0, 1, 11, 74, 81, 92, 172, 231, 233, 234, 235, 236, 255 })
		CHECK(Dark((unsigned char)color) == Black);
}

TEST_CASE("lava that is already dark stays as it is") {
	CHECK(Dark(Ember) == Ember);
	CHECK(Dark(Black) == Black);
	for (int color = 0; color < 256; color++)
		CHECK(Dark(Dark((unsigned char)color)) == Dark((unsigned char)color));
}

TEST_CASE("an animated tile of the lava file is recoloured") {
	LoadedTile lava(LavaPath, true, Isometric, { 234, 237, 81, 111, 11 });
	CHECK(Darken(&lava.tile));
	CHECK(lava.pixels == std::vector<BYTE>({ Black, Ember, Black, Ember, Black }));
}

TEST_CASE("the rock around the lava is left alone") {
	LoadedTile rock(LavaPath, false, Isometric, { 234, 237, 81 });
	CHECK_FALSE(Darken(&rock.tile));
	CHECK(rock.pixels == std::vector<BYTE>({ 234, 237, 81 }));
}

TEST_CASE("another file's animated tiles are left alone") {
	char water[] = "DATA\\GLOBAL\\TILES\\Act3/Kurast/Water.dt1";
	LoadedTile tile(water, true, Isometric, { 234, 237, 81 });
	CHECK_FALSE(Darken(&tile.tile));
	CHECK(tile.pixels == std::vector<BYTE>({ 234, 237, 81 }));
}

TEST_CASE("a run-length block keeps its bytes, which are not all pixels") {
	LoadedTile lava(LavaPath, true, RunLength, { 4, 2, 237, 234, 0, 0 });
	Darken(&lava.tile);
	CHECK(lava.pixels == std::vector<BYTE>({ 4, 2, 237, 234, 0, 0 }));
}

TEST_CASE("a tile whose blocks are not loaded is left alone") {
	LoadedTile lava(LavaPath, true, Isometric, { 237 });
	lava.tile.pBlocks = NULL;
	CHECK_FALSE(Darken(&lava.tile));
	CHECK_FALSE(Darken(NULL));
}
