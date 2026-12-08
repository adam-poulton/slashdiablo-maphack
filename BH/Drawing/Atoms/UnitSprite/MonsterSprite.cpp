#include "MonsterSprite.h"
#include <algorithm>
#include <cstring>
#include <map>
#include "../ItemImage/CellPlace.h"
#include "../../Hook.h"
#include "../../../D2Helpers.h"
#include "../../../D2Ptrs.h"
#include "../../../MPQReader.h"
#ifdef BH_AGENT
#include "../../../Modules/AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

namespace {

// Sprites kept at once. One is a few hundred kilobytes and the largest over a
// megabyte, and there are hundreds of monsters, so not all of them are.
const size_t MostKept = 16;

// The frames the game shows a second of an animation whose speed is 256.
const unsigned long long FramesPerSecond = 25;
const unsigned long long SpeedUnit = 256;

// By what they are drawn from. NULL for one whose files could not be read,
// which is not asked of the archives again.
std::map<std::string, MonsterSprite*> sprites;
unsigned long long asked = 0;

std::string KeyOf(const Sprite::Look& look) {
	std::string key = look.token + "|" + look.weaponClass + "|" + std::to_string(look.paletteShift);
	for (const std::string& variant : look.variants)
		key += "|" + variant;
	return key;
}

bool ReadArchive(const std::string& path, std::vector<uint8_t>& bytes) {
	BufferData file = loadFile(path);
	if (!file.data)
		return false;
	bytes.assign(file.data, file.data + file.size);
	delete[] file.data;
	return true;
}

// A change of resolution drops the renderer's textures in the middle of a game.
void FollowScreen() {
	static unsigned int screenWidth = 0, screenHeight = 0;
	if (screenWidth == Hook::GetScreenWidth() && screenHeight == Hook::GetScreenHeight())
		return;
	screenWidth = Hook::GetScreenWidth();
	screenHeight = Hook::GetScreenHeight();
	MonsterSprite::ForgetAllTextures();
}

}	// namespace

// D2CMP_DeleteCellFile has the renderer let go of the textures it made of the
// cells and frees what D2CMP_InitCellFile added to them, but not the file.
MonsterSprite::~MonsterSprite() {
	if (cells) {
		D2CMP_DeleteCellFile(cells);
		delete[] (uint8_t*)cells;
	}
}

MonsterSprite* MonsterSprite::Load(const Sprite::Look& look, const std::string& name) {
	MonsterSprite* sprite = new MonsterSprite();
	if (!Sprite::BuildSheet(look, ReadArchive, sprite->sheet)) {
		delete sprite;
		return NULL;
	}
	// D2CMP_InitCellFile turns the file into a cell file where it lies.
	uint8_t* file = new uint8_t[sprite->sheet.cells.size()];
	memcpy(file, sprite->sheet.cells.data(), sprite->sheet.cells.size());
	sprite->cells = InitCellFile((CellFile*)file);
	sprite->sheet.cells.clear();
	sprite->sheet.cells.shrink_to_fit();
	sprite->name = name;
	return sprite;
}

const MonsterSprite* MonsterSprite::Find(const Sprite::Look& look) {
	if (look.token.empty())
		return NULL;
	FollowScreen();
	const std::string key = KeyOf(look);
	std::map<std::string, MonsterSprite*>::iterator found = sprites.find(key);
	if (found == sprites.end()) {
		found = sprites.emplace(key, Load(look, look.token)).first;

		size_t kept = 0;
		std::map<std::string, MonsterSprite*>::iterator oldest = sprites.end();
		for (std::map<std::string, MonsterSprite*>::iterator at = sprites.begin();
				at != sprites.end(); ++at) {
			if (!at->second)
				continue;
			kept++;
			if (at != found && (oldest == sprites.end() || at->second->usedAt < oldest->second->usedAt))
				oldest = at;
		}
		if (kept > MostKept && oldest != sprites.end()) {
			delete oldest->second;
			sprites.erase(oldest);
		}
	}
	if (found->second)
		found->second->usedAt = ++asked;
	return found->second;
}

// D2CMP_InitCellFile gives each cell 0x2C bytes for the renderer to note its
// textures in. The renderer reads zeros there as a cell it has not seen, and a
// texture it still holds only ever writes zeros back.
void MonsterSprite::ForgetTextures() const {
	const size_t notesSize = 0x2C;
	const DWORD count = cells->numdirs * cells->numcells;
	for (DWORD i = 0; i < count; i++)
		memset((void*)cells->cells[i]->lpParent, 0, notesSize);
}

void MonsterSprite::ForgetAllTextures() {
	for (const std::pair<const std::string, MonsterSprite*>& sprite : sprites) {
		if (sprite.second)
			sprite.second->ForgetTextures();
	}
}

void MonsterSprite::Draw(int x, int y, unsigned int firstLine, unsigned int lines, int firstColumn,
		int lastColumn) const {
	if (sheet.frames.empty() || firstLine >= GetYSize() || lines == 0)
		return;
	lines = (std::min)(lines, GetYSize() - firstLine);
	FollowScreen();

	const unsigned long long ticks = GetTickCount64();
	const size_t frame = (size_t)((ticks * FramesPerSecond * sheet.speed / (SpeedUnit * 1000)) %
		sheet.frames.size());

#ifdef BH_AGENT
	Agent::DrawLog::Image("monster " + name, x, y + (int)firstLine, (int)GetXSize(), (int)lines);
#endif
	const bool glide = *p_D2GFX_VideoMode == VIDEO_MODE_GLIDE;
	const int top = y + (int)firstLine, bottom = top + (int)lines - 1;
	for (const Sprite::Piece& piece : sheet.frames[frame]) {
		const int pieceTop = y + piece.y - sheet.box.top;
		const int first = (std::max)(top, pieceTop);
		const int last = (std::min)(bottom, pieceTop + (int)piece.height - 1);
		if (first > last)
			continue;

		// The game's cell context is 0x48 bytes, zeroed, with the cell file at 0x34.
		struct {
			CellContext context;
			DWORD rest[4];
		} cell = {};
		cell.context.nCellNo = piece.cell;
		cell.context.pCellFile = cells;
		CellPlace place = PlaceCell(pieceTop, (int)piece.height, first - pieceTop, last - first + 1,
			glide);
		CellClip clip = { firstColumn, lastColumn, place.clipTop, place.clipBottom };
		D2GFX_DrawAutomapCell(&cell.context, x + piece.x - sheet.box.left, place.y, &clip,
			piece.drawMode);
	}
}
