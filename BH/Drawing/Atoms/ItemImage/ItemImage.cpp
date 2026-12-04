#include "ItemImage.h"
#include <algorithm>
#include <map>
#include <tuple>
#include "CellColors.h"
#include "CellPlace.h"
#include "CellSize.h"
#include "../../Hook.h"
#include "../../../D2Helpers.h"
#include "../../../D2Ptrs.h"
#include "../../../MPQReader.h"
#ifdef BH_AGENT
#include "../../../Modules/AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

static std::map<std::tuple<std::string, int, int>, const ItemImage*> images;

// D2WIN_LoadCellFile answers for a file that is not there with whatever was on
// its stack, so the file is read and looked over here and only then handed to
// the game.
const ItemImage* ItemImage::Load(const ItemPicture& picture) {
	BufferData file = loadFile("data\\global\\items\\" + picture.file + ".dc6");
	if (!file.data)
		return NULL;
	unsigned int width, height;
	if (!ReadCellSize(file.data, file.size, width, height)) {
		delete[] file.data;
		return NULL;
	}
	// Colored here because the game's clipped draw call takes no color table.
	if (picture.color >= 0) {
		const BYTE* colors = D2CMP_GetItemColors(picture.table, picture.color);
		if (colors)
			ColorCells(file.data, colors);
	}
	return new ItemImage(picture.file, InitCellFile((CellFile*)file.data), width, height);
}

const ItemImage* ItemImage::Find(const ItemPicture& picture) {
	if (picture.file.empty())
		return NULL;
	const auto key = std::make_tuple(picture.file, picture.table, picture.color);
	auto found = images.find(key);
	if (found == images.end())
		found = images.emplace(key, Load(picture)).first;
	return found->second;
}

// D2CMP_InitCellFile gives each cell 0x2C bytes for the renderer to note its
// textures in. The renderer reads zeros there as a cell it has not seen, and a
// texture it still holds only ever writes zeros back.
void ItemImage::ForgetTextures() const {
	const size_t notesSize = 0x2C;
	const DWORD count = cells->numdirs * cells->numcells;
	for (DWORD i = 0; i < count; i++)
		memset((void*)cells->cells[i]->lpParent, 0, notesSize);
}

void ItemImage::ForgetAllTextures() {
	for (const auto& image : images) {
		if (image.second)
			image.second->ForgetTextures();
	}
}

void ItemImage::Draw(int x, int y, unsigned int firstLine, unsigned int lines) const {
	if (firstLine >= ySize || lines == 0)
		return;
	lines = (std::min)(lines, ySize - firstLine);

	// A change of resolution drops the renderer's textures in the middle of a game.
	static unsigned int screenWidth = 0, screenHeight = 0;
	if (screenWidth != Hook::GetScreenWidth() || screenHeight != Hook::GetScreenHeight()) {
		screenWidth = Hook::GetScreenWidth();
		screenHeight = Hook::GetScreenHeight();
		ForgetAllTextures();
	}

#ifdef BH_AGENT
	Agent::DrawLog::Image(name, x, y + (int)firstLine, (int)xSize, (int)lines);
#endif
	// The game's cell context is 0x48 bytes, zeroed, with the cell file at 0x34.
	struct {
		CellContext context;
		DWORD rest[4];
	} cell = {};
	cell.context.pCellFile = cells;
	CellPlace place = PlaceCell(y, (int)ySize, (int)firstLine, (int)lines,
		*p_D2GFX_VideoMode == VIDEO_MODE_GLIDE);
	CellClip clip = { 0, (int)Hook::GetScreenWidth() - 1, place.clipTop, place.clipBottom };
	D2GFX_DrawAutomapCell(&cell.context, x, place.y, &clip, DRAW_MODE_NORMAL);
}
