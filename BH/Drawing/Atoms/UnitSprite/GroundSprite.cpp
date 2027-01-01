#include "GroundSprite.h"
#include <map>
#include "CellEncode.h"
#include "Dc6.h"
#include "MadeCells.h"
#include "SpriteSheet.h"
#ifdef BH_AGENT
#include "../../../Modules/AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

static std::map<std::string, const GroundSprite*> sprites;

// Its frames are the item flipping through the air, and the last is how it lies.
const GroundSprite* GroundSprite::Load(const std::string& name) {
	std::vector<uint8_t> file;
	Sprite::Facing flips;
	if (!ReadArchive("data\\global\\items\\" + name + ".dc6", file) ||
			!Sprite::DecodeDc6(file.data(), file.size(), 0, flips) || flips.frames.empty())
		return NULL;
	const size_t last = flips.frames.size() - 1, stride = (size_t)flips.box.Width();
	const Sprite::Box lying = Sprite::InkOf(flips, last);
	if (lying.Empty() || lying.Width() > Sprite::MostCellSide || lying.Height() > Sprite::MostCellSide)
		return NULL;
	const uint8_t* from = &flips.frames[last][(size_t)(lying.top - flips.box.top) * stride +
		(lying.left - flips.box.left)];
	GroundSprite* sprite = new GroundSprite();
	sprite->name = name;
	sprite->box = lying;
	sprite->cells = new MadeCells(Sprite::PackCells({ Sprite::EncodeCell(from, stride, lying.Width(),
		lying.Height()) }));
	return sprite;
}

const GroundSprite* GroundSprite::Find(const std::string& name) {
	if (name.empty())
		return NULL;
	std::map<std::string, const GroundSprite*>::iterator found = sprites.find(name);
	if (found == sprites.end())
		found = sprites.emplace(name, Load(name)).first;
	return found->second;
}

void GroundSprite::Draw(int x, int y, const Sprite::Box& within) const {
#ifdef BH_AGENT
	Agent::DrawLog::Image(name, x + box.left, y + box.top, box.Width(), box.Height());
#endif
	cells->Draw(0, x + box.left, y + box.top, (unsigned int)box.Height(), within,
		Sprite::DrawModeNormal);
}
