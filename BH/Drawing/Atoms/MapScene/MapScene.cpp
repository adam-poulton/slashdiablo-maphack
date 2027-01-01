#include "MapScene.h"
#include <string>
#include "../UnitSprite/CellEncode.h"
#include "../UnitSprite/MadeCells.h"
#include "../UnitSprite/SpriteSheet.h"
#include "../../../D2Ptrs.h"
#ifdef BH_AGENT
#include "../../../Modules/AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

namespace {

const char* const StarMap = "data\\global\\tiles\\Act4\\Diab\\Heart.ds1";
const char* const StarTiles[] = {
	"data\\global\\tiles\\Act4\\Diab\\Floor.dt1",
	"data\\global\\tiles\\Act4\\Diab\\Walls.dt1",
	"data\\global\\tiles\\Act4\\Lava\\Floor.dt1",
	"data\\global\\tiles\\Act4\\Lava\\Walls.dt1",
	"data\\global\\tiles\\Act4\\Lava\\FloorNew.dt1",
	"data\\global\\tiles\\Act4\\Lava\\Rocks.dt1",
};
const int StarAct = 3;						// counted from 0
const int StarColumn = 10, StarRow = 10;	// the tile in the middle of it

std::string PaletteOf(int act) {
	return "data\\global\\palette\\ACT" + std::to_string(act + 1) + "\\pal.dat";
}

// Which square a pixel is in, left of and over the first of them as well.
int SquareOf(int at) {
	const int side = Sprite::MostCellSide;
	return at >= 0 ? at / side : -((side - 1 - at) / side);
}

}	// namespace

MapScene::MapScene() : laid(false), act(-1) {
	std::vector<uint8_t> map;
	std::vector<std::vector<uint8_t>> files;
	if (!ReadArchive(StarMap, map) || !ReadArchive(PaletteOf(StarAct), palette))
		return;
	for (const char* path : StarTiles) {
		files.push_back(std::vector<uint8_t>());
		if (!ReadArchive(path, files.back()))
			return;
	}
	laid = scene.Lay(map, files);
}

MapScene& MapScene::Star() {
	static MapScene star;
	return star;
}

// Each act has a palette of its own, and a cell is drawn in the one the game is in.
void MapScene::Follow(int nowIn) {
	if (nowIn == act)
		return;
	act = nowIn;
	for (const std::pair<const std::pair<int, int>, MadeCells*>& square : squares)
		delete square.second;
	squares.clear();
	std::vector<uint8_t> shown;
	ReadArchive(PaletteOf(act), shown);
	nearest = MapTiles::MatchPalette(palette, shown);
}

const MadeCells* MapScene::Square(int column, int row) {
	const std::pair<int, int> at(column, row);
	const std::map<std::pair<int, int>, MadeCells*>::const_iterator known = squares.find(at);
	if (known != squares.end())
		return known->second;
	const int side = Sprite::MostCellSide;
	std::vector<uint8_t> pixels = scene.Paint(column * side, row * side, side, side);
	bool painted = false;
	for (uint8_t& pixel : pixels) {
		pixel = nearest[pixel];
		painted = painted || pixel != 0;
	}
	MadeCells* made = !painted ? NULL :
		new MadeCells(Sprite::PackCells({ Sprite::EncodeCell(pixels.data(), side, side, side) }));
	squares[at] = made;
	return made;
}

void MapScene::Draw(int x, int y, int fromMiddleX, int fromMiddleY, const Sprite::Box& within) {
	const UnitAny* player = D2CLIENT_GetPlayerUnit();
	if (!laid || !player || within.Empty())
		return;
	Follow((int)player->dwAct);

#ifdef BH_AGENT
	Agent::DrawLog::Image("ground", within.left, within.top, within.Width(), within.Height());
#endif
	// Where on the screen the scene's own first pixel goes.
	const int originX = x - MapTiles::Scene::MiddleX(StarColumn, StarRow) - fromMiddleX;
	const int originY = y - MapTiles::Scene::MiddleY(StarColumn, StarRow) - fromMiddleY;
	const int side = Sprite::MostCellSide;
	for (int row = SquareOf(within.top - originY); row <= SquareOf(within.bottom - originY); row++)
		for (int column = SquareOf(within.left - originX); column <= SquareOf(within.right - originX);
				column++)
			if (const MadeCells* square = Square(column, row))
				square->Draw(0, originX + column * side, originY + row * side, side, within,
					Sprite::DrawModeNormal);
}
