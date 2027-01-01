#include "MadeCells.h"
#include <algorithm>
#include <cstring>
#include <set>
#include "../ItemImage/CellPlace.h"
#include "../../Hook.h"
#include "../../../D2Helpers.h"
#include "../../../D2Ptrs.h"
#include "../../../MPQReader.h"

using namespace Drawing;

namespace {

// Every one there is, for a renderer that has dropped its textures.
std::set<const MadeCells*>& All() {
	static std::set<const MadeCells*> all;
	return all;
}

// A change of resolution drops the renderer's textures in the middle of a game.
void FollowScreen() {
	static unsigned int screenWidth = 0, screenHeight = 0;
	if (screenWidth == Hook::GetScreenWidth() && screenHeight == Hook::GetScreenHeight())
		return;
	screenWidth = Hook::GetScreenWidth();
	screenHeight = Hook::GetScreenHeight();
	MadeCells::ForgetAllTextures();
}

}	// namespace

// D2CMP_InitCellFile turns the file into a cell file where it lies.
MadeCells::MadeCells(const std::vector<uint8_t>& file) {
	uint8_t* held = new uint8_t[file.size()];
	memcpy(held, file.data(), file.size());
	cells = InitCellFile((CellFile*)held);
	All().insert(this);
}

// D2CMP_DeleteCellFile has the renderer let go of the textures it made of the
// cells and frees what D2CMP_InitCellFile added to them, but not the file.
MadeCells::~MadeCells() {
	All().erase(this);
	D2CMP_DeleteCellFile(cells);
	delete[] (uint8_t*)cells;
}

// D2CMP_InitCellFile gives each cell 0x2C bytes for the renderer to note its
// textures in. The renderer reads zeros there as a cell it has not seen, and a
// texture it still holds only ever writes zeros back.
void MadeCells::ForgetTextures() const {
	const size_t notesSize = 0x2C;
	const DWORD count = cells->numdirs * cells->numcells;
	for (DWORD i = 0; i < count; i++)
		memset((void*)cells->cells[i]->lpParent, 0, notesSize);
}

void MadeCells::ForgetAllTextures() {
	for (const MadeCells* each : All())
		each->ForgetTextures();
}

void MadeCells::Draw(unsigned int cell, int x, int y, unsigned int height,
		const Sprite::Box& within, unsigned int drawMode) const {
	const int first = (std::max)(within.top, y);
	const int last = (std::min)(within.bottom, y + (int)height - 1);
	if (first > last)
		return;
	FollowScreen();

	CellContext context = {};
	context.nCellNo = cell;
	context.pCellFile = cells;
	CellPlace place = PlaceCell(y, (int)height, first - y, last - first + 1,
		*p_D2GFX_VideoMode == VIDEO_MODE_GLIDE);
	CellClip clip = { within.left, within.right, place.clipTop, place.clipBottom };
	D2GFX_DrawAutomapCell(&context, x, place.y, &clip, drawMode);
}

bool Drawing::ReadArchive(const std::string& path, std::vector<uint8_t>& bytes) {
	BufferData file = loadFile(path);
	if (!file.data)
		return false;
	bytes.assign(file.data, file.data + file.size);
	delete[] file.data;
	return true;
}
