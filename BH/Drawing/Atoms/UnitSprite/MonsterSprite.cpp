#include "MonsterSprite.h"
#include <algorithm>
#include <map>
#include <Windows.h>
#include "MadeCells.h"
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

}	// namespace

MonsterSprite::~MonsterSprite() {
	delete cells;
}

MonsterSprite* MonsterSprite::Load(const Sprite::Look& look, const std::string& name) {
	MonsterSprite* sprite = new MonsterSprite();
	if (!Sprite::BuildSheet(look, ReadArchive, sprite->sheet)) {
		delete sprite;
		return NULL;
	}
	sprite->cells = new MadeCells(sprite->sheet.cells);
	sprite->sheet.cells.clear();
	sprite->sheet.cells.shrink_to_fit();
	sprite->name = name;
	return sprite;
}

const MonsterSprite* MonsterSprite::Find(const Sprite::Look& look) {
	if (look.token.empty())
		return NULL;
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

void MonsterSprite::Draw(int x, int y, unsigned int firstLine, unsigned int lines, int firstColumn,
		int lastColumn) const {
	if (sheet.frames.empty() || firstLine >= GetYSize() || lines == 0)
		return;
	lines = (std::min)(lines, GetYSize() - firstLine);

	const unsigned long long ticks = GetTickCount64();
	const size_t frame = (size_t)((ticks * FramesPerSecond * sheet.speed / (SpeedUnit * 1000)) %
		sheet.frames.size());

#ifdef BH_AGENT
	Agent::DrawLog::Image("monster " + name, x, y + (int)firstLine, (int)GetXSize(), (int)lines);
#endif
	const Sprite::Box within(firstColumn, y + (int)firstLine, lastColumn,
		y + (int)(firstLine + lines) - 1);
	for (const Sprite::Piece& piece : sheet.frames[frame])
		cells->Draw(piece.cell, x + piece.x - sheet.box.left, y + piece.y - sheet.box.top,
			piece.height, within, piece.drawMode);
}
