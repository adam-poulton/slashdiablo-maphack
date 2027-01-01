#include "doctest.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>
#include "Drawing/Atoms/UnitSprite/CellEncode.h"
#include "Drawing/Atoms/UnitSprite/Cof.h"
#include "Drawing/Atoms/UnitSprite/Dc6.h"
#include "Drawing/Atoms/UnitSprite/Dcc.h"
#include "Drawing/Atoms/UnitSprite/SpriteSheet.h"

/*
 * How a unit's picture is put together out of the game's files: which parts a
 * .cof names, what a .dc6 holds, and the sheet the two are made into for the
 * game to draw.
 *
 * The files are written here a byte at a time, small enough to read. A .dcc is
 * packed too tightly for that, so its reader is checked against the game's own
 * files where the pictures are looked at, and here only for not trusting what
 * it is handed.
 */

using namespace Drawing::Sprite;

namespace {

typedef std::vector<uint8_t> Bytes;

void Put(Bytes& bytes, size_t at, uint32_t value) {
	memcpy(&bytes[at], &value, sizeof(value));
}

struct Layer {
	uint8_t component;
	bool blended;
	uint8_t drawMode;
	const char* weaponClass;
};

// order names the components back to front, a frame after a frame of a facing
// after a facing. Left empty, every frame draws the layers as they are listed.
Bytes MakeCof(uint8_t frames, uint8_t directions, uint32_t speed, const std::vector<Layer>& layers,
		Bytes order = Bytes()) {
	Bytes cof(28, 0);
	cof[0] = (uint8_t)layers.size();
	cof[1] = frames;
	cof[2] = directions;
	Put(cof, 24, speed);
	for (const Layer& layer : layers) {
		Bytes record(9, 0);
		record[0] = layer.component;
		record[3] = layer.blended ? 1 : 0;
		record[4] = layer.drawMode;
		memcpy(&record[5], layer.weaponClass, strlen(layer.weaponClass));
		cof.insert(cof.end(), record.begin(), record.end());
	}
	cof.insert(cof.end(), frames, 0);
	if (order.empty()) {
		for (int i = 0; i < frames * directions; i++)
			for (const Layer& layer : layers)
				order.push_back(layer.component);
	}
	cof.insert(cof.end(), order.begin(), order.end());
	return cof;
}

struct Cell {
	int width, height;
	int x, y;			// of its bottom left corner
	Bytes pixels;		// a row after a row from the top, 0 for clear
};

// A .dc6 of one facing.
Bytes MakeDc6(const std::vector<Cell>& cells) {
	Bytes file(0x18 + cells.size() * 4, 0);
	Put(file, 0x00, 6);
	Put(file, 0x04, 1);
	Put(file, 0x0C, 0xEEEEEEEE);
	Put(file, 0x10, 1);
	Put(file, 0x14, (uint32_t)cells.size());
	for (size_t i = 0; i < cells.size(); i++) {
		const Cell& cell = cells[i];
		Put(file, 0x18 + i * 4, (uint32_t)file.size());
		Bytes data;
		for (int y = cell.height - 1; y >= 0; y--) {
			for (int x = 0; x < cell.width; x++) {
				const uint8_t pixel = cell.pixels[(size_t)y * cell.width + x];
				if (pixel) {
					data.push_back(1);
					data.push_back(pixel);
				} else {
					data.push_back(0x81);
				}
			}
			data.push_back(0x80);
		}
		Bytes header(0x20, 0);
		Put(header, 0x04, (uint32_t)cell.width);
		Put(header, 0x08, (uint32_t)cell.height);
		Put(header, 0x0C, (uint32_t)cell.x);
		Put(header, 0x10, (uint32_t)cell.y);
		Put(header, 0x1C, (uint32_t)data.size());
		file.insert(file.end(), header.begin(), header.end());
		file.insert(file.end(), data.begin(), data.end());
		file.insert(file.end(), 3, 0xEE);
	}
	return file;
}

typedef std::map<std::string, Bytes> Files;

FileReader From(const Files& files) {
	return [&files](const std::string& path, Bytes& bytes) {
		Files::const_iterator found = files.find(path);
		if (found == files.end())
			return false;
		bytes = found->second;
		return true;
	};
}

const char* const Folder = "data\\global\\monsters\\FA\\";

Look Fallen() {
	Look look;
	look.token = "FA";
	look.weaponClass = "hth";
	look.variants[1] = "lit";		// TR
	return look;
}

// What a piece of a sheet shows, a row after a row from its top.
Bytes PixelsOf(const Sheet& sheet, const Piece& piece) {
	Facing cells;
	REQUIRE(DecodeDc6(sheet.cells.data(), sheet.cells.size(), 0, cells));
	REQUIRE(piece.cell < cells.frames.size());
	Bytes pixels;
	// Every cell hangs up and right from the one corner they share.
	for (int y = 0; y < (int)piece.height; y++)
		for (int x = 0; x < (int)piece.width; x++)
			pixels.push_back(cells.frames[piece.cell][
				(size_t)(cells.box.Height() - (int)piece.height + y) * cells.box.Width() + x]);
	return pixels;
}

}  // namespace

TEST_CASE("A .cof names the parts of an animation and which is drawn over which") {
	Bytes file = MakeCof(2, 1, 256, { { 1, false, 0, "hth" }, { 5, true, 3, "1hs" } },
		{ 1, 5, 5, 1 });
	Cof cof;
	REQUIRE(ParseCof(file.data(), file.size(), cof));
	CHECK(cof.frames == 2);
	CHECK(cof.directions == 1);
	CHECK(cof.speed == 256);
	REQUIRE(cof.layers.size() == 2);
	CHECK(cof.layers[0].component == 1);
	CHECK_FALSE(cof.layers[0].blended);
	CHECK(cof.layers[0].weaponClass == "hth");
	CHECK(cof.layers[1].component == 5);
	CHECK(cof.layers[1].blended);
	CHECK(cof.layers[1].drawMode == 3);
	CHECK(cof.layers[1].weaponClass == "1hs");
	CHECK(cof.DrawOrder(0, 0) == std::vector<unsigned int>({ 0, 1 }));
	CHECK(cof.DrawOrder(0, 1) == std::vector<unsigned int>({ 1, 0 }));

	SUBCASE("one cut short is not read") {
		CHECK_FALSE(ParseCof(file.data(), file.size() - 1, cof));
		CHECK_FALSE(ParseCof(file.data(), 10, cof));
		CHECK_FALSE(ParseCof(NULL, 0, cof));
	}
	SUBCASE("nor is one naming a part there is none of") {
		file[28] = (uint8_t)ComponentCount;
		CHECK_FALSE(ParseCof(file.data(), file.size(), cof));
	}
	SUBCASE("nor one with nothing in it") {
		file[1] = 0;
		CHECK_FALSE(ParseCof(file.data(), file.size(), cof));
	}
}

TEST_CASE("A .dc6 holds each frame up and right from where it is put") {
	Bytes file = MakeDc6({
		{ 2, 2, 3, 10, { 1, 0,
						 2, 3 } },
		{ 1, 1, 0, 0, { 7 } },
	});
	CHECK(Dc6Directions(file.data(), file.size()) == 1);
	Facing facing;
	REQUIRE(DecodeDc6(file.data(), file.size(), 0, facing));
	REQUIRE(facing.frames.size() == 2);
	CHECK(facing.box.left == 0);
	CHECK(facing.box.top == 0);
	CHECK(facing.box.right == 4);
	CHECK(facing.box.bottom == 10);

	// The first frame's lower row is on the line it is put at.
	const int width = facing.box.Width();
	CHECK(facing.frames[0][(size_t)9 * width + 3] == 1);
	CHECK(facing.frames[0][(size_t)9 * width + 4] == 0);
	CHECK(facing.frames[0][(size_t)10 * width + 3] == 2);
	CHECK(facing.frames[0][(size_t)10 * width + 4] == 3);
	CHECK(facing.frames[1][0] == 7);
	CHECK(facing.frames[1][(size_t)10 * width + 3] == 0);

	SUBCASE("one cut short is not read") {
		CHECK_FALSE(DecodeDc6(file.data(), file.size() - 20, 0, facing));
		CHECK(facing.frames.empty());
		CHECK_FALSE(DecodeDc6(file.data(), 0x10, 0, facing));
	}
	SUBCASE("nor a facing it has none of") {
		CHECK_FALSE(DecodeDc6(file.data(), file.size(), 1, facing));
	}
}

TEST_CASE("Pixels made into cells are read back as they were") {
	// Four pixels to a line, and the last of them is not the cell's.
	const Bytes pixels = { 0, 5, 0, 9,
						   0, 0, 0, 9,
						   7, 0, 8, 9 };
	Bytes wide(300, 0);
	wide[0] = 3;
	wide[299] = 4;
	const Bytes file = PackCells({ EncodeCell(pixels.data(), 4, 3, 3),
		EncodeCell(wide.data(), 300, 300, 1) });
	Facing cells;
	REQUIRE(DecodeDc6(file.data(), file.size(), 0, cells));
	REQUIRE(cells.frames.size() == 2);
	const int width = cells.box.Width(), height = cells.box.Height();
	REQUIRE(width == 300);
	REQUIRE(height == 3);
	const Bytes lines[] = { { 0, 5, 0 }, { 0, 0, 0 }, { 7, 0, 8 } };
	for (size_t y = 0; y < 3; y++)
		CHECK(Bytes(&cells.frames[0][y * width], &cells.frames[0][y * width] + 3) == lines[y]);
	CHECK(Bytes(&cells.frames[1][(size_t)2 * width], &cells.frames[1][(size_t)2 * width] + 300) == wide);
}

TEST_CASE("The ink of a frame is the least box that holds what is painted") {
	const Bytes file = MakeDc6({
		{ 2, 2, 3, 10, { 0, 0,
						 0, 3 } },
		{ 1, 1, 0, 0, { 0 } },
	});
	Facing facing;
	REQUIRE(DecodeDc6(file.data(), file.size(), 0, facing));
	const Box ink = InkOf(facing, 0);
	CHECK(ink.left == 4);
	CHECK(ink.right == 4);
	CHECK(ink.top == 10);
	CHECK(ink.bottom == 10);
	CHECK(InkOf(facing, 1).Empty());
}

TEST_CASE("A sheet is each frame of a unit standing, cut to what is painted") {
	Files files;
	files[std::string(Folder) + "COF\\FANUhth.cof"] = MakeCof(2, 1, 200, { { 1, false, 0, "hth" } });
	files[std::string(Folder) + "TR\\FATRlitNUhth.dc6"] = MakeDc6({
		{ 3, 2, -1, 0, { 0, 5, 0,
						 6, 7, 0 } },
		{ 3, 2, -1, 0, { 0, 0, 8,
						 0, 0, 0 } },
	});
	Sheet sheet;
	REQUIRE(BuildSheet(Fallen(), From(files), sheet));
	CHECK(sheet.speed == 200);
	REQUIRE(sheet.frames.size() == 2);

	// The first frame has nothing in its last column, the second only its
	// top right pixel.
	REQUIRE(sheet.frames[0].size() == 1);
	const Piece& first = sheet.frames[0][0];
	CHECK(first.x == -1);
	CHECK(first.y == -1);
	CHECK(first.width == 2);
	CHECK(first.height == 2);
	CHECK(first.drawMode == DrawModeNormal);
	CHECK(PixelsOf(sheet, first) == Bytes({ 0, 5, 6, 7 }));

	REQUIRE(sheet.frames[1].size() == 1);
	const Piece& second = sheet.frames[1][0];
	CHECK(second.x == 1);
	CHECK(second.y == -1);
	CHECK(second.width == 1);
	CHECK(second.height == 1);
	CHECK(PixelsOf(sheet, second) == Bytes({ 8 }));

	// What every frame fits in, about the unit's feet.
	CHECK(sheet.box.left == -1);
	CHECK(sheet.box.top == -1);
	CHECK(sheet.box.right == 1);
	CHECK(sheet.box.bottom == 0);
}

TEST_CASE("A sheet's colours go through the row of the unit's palette shifts it is given") {
	Files files;
	files[std::string(Folder) + "COF\\FANUhth.cof"] = MakeCof(1, 1, 256, { { 1, false, 0, "hth" } });
	files[std::string(Folder) + "TR\\FATRlitNUhth.dc6"] = MakeDc6({ { 2, 1, 0, 0, { 4, 9 } } });
	Bytes shifts(3 * 256, 0);
	shifts[2 * 256 + 4] = 40;
	shifts[2 * 256 + 9] = 90;
	files[std::string(Folder) + "COF\\palshift.dat"] = shifts;

	Look look = Fallen();
	look.paletteShift = 2;
	Sheet sheet;
	REQUIRE(BuildSheet(look, From(files), sheet));
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 40, 90 }));

	// A row the file does not reach leaves the colours as they are.
	look.paletteShift = 3;
	REQUIRE(BuildSheet(look, From(files), sheet));
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 4, 9 }));
}

TEST_CASE("The parts of a frame are drawn in the order its .cof gives that frame") {
	Files files;
	files[std::string(Folder) + "COF\\FANUhth.cof"] = MakeCof(2, 1, 256,
		{ { 1, false, 0, "hth" }, { 5, false, 0, "hth" } }, { 1, 5, 5, 1 });
	files[std::string(Folder) + "TR\\FATRlitNUhth.dc6"] = MakeDc6({
		{ 2, 1, 0, 0, { 1, 1 } }, { 2, 1, 0, 0, { 1, 1 } } });
	files[std::string(Folder) + "RH\\FARHaxeNUhth.dc6"] = MakeDc6({
		{ 1, 1, 1, 0, { 2 } }, { 1, 1, 1, 0, { 2 } } });
	Look look = Fallen();
	look.variants[5] = "axe";

	Sheet sheet;
	REQUIRE(BuildSheet(look, From(files), sheet));
	REQUIRE(sheet.frames.size() == 2);
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 1, 2 }));
	CHECK(PixelsOf(sheet, sheet.frames[1][0]) == Bytes({ 1, 1 }));

	// A part the unit wears none of is left out, whatever the .cof lists.
	look.variants[5] = "";
	REQUIRE(BuildSheet(look, From(files), sheet));
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 1, 1 }));
}

TEST_CASE("A part drawn blended is a piece of its own, between what is under it and over it") {
	Files files;
	files[std::string(Folder) + "COF\\FANUhth.cof"] = MakeCof(1, 1, 256,
		{ { 1, false, 0, "hth" }, { 8, true, 3, "hth" }, { 5, false, 0, "hth" } });
	files[std::string(Folder) + "TR\\FATRlitNUhth.dc6"] = MakeDc6({ { 1, 1, 0, 0, { 1 } } });
	files[std::string(Folder) + "S1\\FAS1glwNUhth.dc6"] = MakeDc6({ { 1, 1, 0, 0, { 2 } } });
	files[std::string(Folder) + "RH\\FARHaxeNUhth.dc6"] = MakeDc6({ { 1, 1, 4, 0, { 3 } } });
	Look look = Fallen();
	look.variants[8] = "glw";
	look.variants[5] = "axe";

	Sheet sheet;
	REQUIRE(BuildSheet(look, From(files), sheet));
	REQUIRE(sheet.frames.size() == 1);
	REQUIRE(sheet.frames[0].size() == 3);
	CHECK(sheet.frames[0][0].drawMode == DrawModeNormal);
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 1 }));
	CHECK(sheet.frames[0][1].drawMode == 3);
	CHECK(PixelsOf(sheet, sheet.frames[0][1]) == Bytes({ 2 }));
	CHECK(sheet.frames[0][2].drawMode == DrawModeNormal);
	CHECK(sheet.frames[0][2].x == 4);
	CHECK(PixelsOf(sheet, sheet.frames[0][2]) == Bytes({ 3 }));
}

TEST_CASE("A frame larger than a renderer takes is cut into cells that are not") {
	Files files;
	files[std::string(Folder) + "COF\\FANUhth.cof"] = MakeCof(1, 1, 256, { { 1, false, 0, "hth" } });
	files[std::string(Folder) + "TR\\FATRlitNUhth.dc6"] = MakeDc6({ { 300, 1, -100, 0, Bytes(300, 9) } });

	Sheet sheet;
	REQUIRE(BuildSheet(Fallen(), From(files), sheet));
	REQUIRE(sheet.frames[0].size() == 2);
	CHECK(sheet.frames[0][0].x == -100);
	CHECK(sheet.frames[0][0].width == 256);
	CHECK(sheet.frames[0][1].x == 156);
	CHECK(sheet.frames[0][1].width == 44);
	CHECK(PixelsOf(sheet, sheet.frames[0][1]) == Bytes(44, 9));
	CHECK(sheet.box.Width() == 300);
}

TEST_CASE("A unit with no way of standing is shown walking, and one with neither is not shown") {
	Files files;
	files[std::string(Folder) + "COF\\FAWLhth.cof"] = MakeCof(1, 1, 256, { { 1, false, 0, "hth" } });
	files[std::string(Folder) + "TR\\FATRlitWLhth.dc6"] = MakeDc6({ { 1, 1, 0, 0, { 6 } } });

	Sheet sheet;
	REQUIRE(BuildSheet(Fallen(), From(files), sheet));
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 6 }));

	// Standing, where its parts can be read.
	files[std::string(Folder) + "COF\\FANUhth.cof"] = MakeCof(1, 1, 256, { { 1, false, 0, "hth" } });
	REQUIRE(BuildSheet(Fallen(), From(files), sheet));
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 6 }));
	files[std::string(Folder) + "TR\\FATRlitNUhth.dc6"] = MakeDc6({ { 1, 1, 0, 0, { 5 } } });
	REQUIRE(BuildSheet(Fallen(), From(files), sheet));
	CHECK(PixelsOf(sheet, sheet.frames[0][0]) == Bytes({ 5 }));

	Files none;
	CHECK_FALSE(BuildSheet(Fallen(), From(none), sheet));
	CHECK(sheet.frames.empty());
	CHECK(sheet.cells.empty());
}

TEST_CASE("A .dcc that is not one is turned away") {
	Facing facing;
	CHECK(DccDirections(NULL, 0) == 0);
	CHECK_FALSE(DecodeDcc(NULL, 0, 0, facing));

	// The right first byte and a facing or two, then nothing a .dcc could say.
	for (uint8_t fill : { (uint8_t)0x00, (uint8_t)0xFF, (uint8_t)0x5A }) {
		Bytes file(64, fill);
		file[0] = 0x74;
		file[2] = 2;
		Put(file, 3, 4);
		Put(file, 15, 23);
		Put(file, 19, 40);
		CHECK_FALSE(DecodeDcc(file.data(), file.size(), 0, facing));
		CHECK(facing.frames.empty());
	}
}
