#include "GroundView.h"
#include <algorithm>
#include "LookTile.h"
#include "../../Common.h"
#include "../../D2Ptrs.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Atoms/Framehook/Framehook.h"
#include "../../Drawing/Atoms/MapScene/MapScene.h"
#include "../../Drawing/Atoms/Scrollbar/Scrollbar.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Atoms/UnitSprite/GroundSprite.h"
#ifdef BH_AGENT
#include "../AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

// As the game draws a label (D2Client 1.13c, 0x58FB0): its box is this much wider
// than its text and this much less tall, its foot is so far over the point the item
// lies at, and it is filled with black at the first of these, or with navy at the
// second under the mouse.
#define GV_LABEL_WIDER		8
#define GV_LABEL_SHORTER	4
#define GV_LABEL_RISE		16
#define GV_LABEL_TRANS		1
#define GV_LABEL_LIT_TRANS	5
#define GV_LABEL_FONT		1

// Between the items, and between them and the edge of the ground.
#define GV_CLEAR_X			Tokens::Space::XL
#define GV_CLEAR_Y			Tokens::Space::L
#define GV_EDGE_CLEAR		Tokens::Space::S

// How far up or down from the middle of the star is looked at: about it is open floor
// that far, and past it are buildings, which nothing could lie on.
#define GV_FURTHEST			200

#define GV_THUMB_LEAST		12

namespace {
	// Cuts short whichever of a label's lines are wider than there is room for.
	std::string FitLines(const std::string& label, unsigned int room) {
		std::string fitted;
		size_t from = 0;
		while (true) {
			const size_t end = label.find('\n', from);
			fitted += Texthook::Fit(label.substr(from, end - from), room, GV_LABEL_FONT);
			if (end == std::string::npos)
				return fitted;
			fitted += '\n';
			from = end + 1;
		}
	}

	// What an item with no picture of its own is taken to cover.
	const Sprite::Box NoPicture(-8, -8, 8, 8);

	Sprite::Box PictureBox(const std::string& name) {
		const GroundSprite* sprite = GroundSprite::Find(name);
		return sprite ? sprite->GetBox() : NoPicture;
	}
}

GroundView::GroundView(HookGroup* group) : Hook(group, 0, 0), xSize(0), ySize(0), laidFor(0),
		gutter(false), mapped(false), firstRow(0), dragging(false), grabbedAt(0) {}

// They are put down again only where something of them has changed.
void GroundView::SetItems(const std::vector<Item>& shown) {
	Lock();
	if (!(items == shown)) {
		const bool others = items.size() != shown.size();
		items = shown;
		laidFor = 0;
		if (others)
			firstRow = 0;
	}
	Unlock();
}

void GroundView::SetMarker(const MapIconStyle& shown) {
	Lock();
	mapped = true;
	marker = shown;
	Unlock();
}

void GroundView::Place(unsigned int x, unsigned int y, unsigned int width, unsigned int height) {
	Lock();
	SetBaseX(x);
	SetBaseY(y);
	xSize = width;
	ySize = height;
	Unlock();
}

// What the ground is drawn in, within its edge. The map's box shares an edge with it.
Sprite::Box GroundView::Inside() {
	const int left = (int)GetX() + (mapped ? LookTile::MapWidth() - 1 : 0), top = (int)GetY();
	const int right = (int)GetX() + (int)xSize - (gutter ? (int)Scrollbar::GutterWidth() : 0);
	return Sprite::Box(left + 1, top + 1, right - 2, top + (int)ySize - 2);
}

void GroundView::LayItems(int width) {
	const int room = width - 2 * GV_EDGE_CLEAR;
	labels.clear();
	std::vector<GroundSpots::Room> rooms;
	const DWORD font = D2WIN_SetTextSize(GV_LABEL_FONT);
	for (const Item& item : items) {
		const Sprite::Box picture = PictureBox(item.picture);
		Label label = { std::wstring(), 0, 0 };
		if (!item.label.empty()) {
			wchar_t* text = AnsiToUnicode(FitLines(item.label, room - GV_LABEL_WIDER).c_str());
			DWORD across = 0, down = 0;
			D2WIN_GetTextSize(text, &across, &down);
			label.text = text;
			label.width = (int)across + GV_LABEL_WIDER;
			label.height = (int)down - GV_LABEL_SHORTER;
			delete[] text;
		}
		labels.push_back(label);
		rooms.push_back({ (std::max)(label.width / 2, -picture.left),
			(std::max)(label.width - label.width / 2, picture.right + 1),
			(std::max)(label.height + GV_LABEL_RISE, -picture.top),
			(std::max)(picture.bottom + 1, 0) });
	}
	D2WIN_SetTextSize(font);
	ground = GroundSpots::Lay(rooms, room, GV_CLEAR_X, GV_CLEAR_Y);
}

int GroundView::RowFoot(unsigned int row) const {
	return row + 1 < ground.rows.size() ? ground.rows[row + 1] - GV_CLEAR_Y : ground.height;
}

// The furthest down the rows can be scrolled: the last of them are all in view.
unsigned int GroundView::MostFirst(int height) const {
	unsigned int first = ground.rows.empty() ? 0 : (unsigned int)ground.rows.size() - 1;
	while (first > 0 && ground.height - ground.rows[first - 1] <= height - 2 * GV_EDGE_CLEAR)
		first--;
	return first;
}

// Where on the screen the items' ground starts: in the middle of the view while all
// of it is in view, and otherwise with the first row at its top.
int GroundView::OriginY(const Sprite::Box& inside) const {
	return MostFirst(inside.Height()) == 0 ?
		inside.top + (inside.Height() - ground.height) / 2 :
		inside.top + GV_EDGE_CLEAR - ground.rows[firstRow];
}

// How far down from the middle of the star the middle of the view is.
int GroundView::LookedAt(const Sprite::Box& inside) const {
	const unsigned int most = MostFirst(inside.Height());
	if (most == 0)
		return 0;
	const int first = inside.Height() / 2 - GV_EDGE_CLEAR - ground.height / 2;
	return GroundSpots::Within(first + ground.rows[firstRow], first, first + ground.rows[most],
		GV_FURTHEST);
}

Sprite::Box GroundView::LabelBox(size_t item, const Sprite::Box& inside) const {
	const int left = inside.left + inside.Width() / 2 + ground.spots[item].x - labels[item].width / 2;
	const int foot = OriginY(inside) + ground.spots[item].y - GV_LABEL_RISE;
	return Sprite::Box(left, foot - labels[item].height, left + labels[item].width - 1, foot);
}

// The item whose label or picture is at a point, by its place, or -1. A label is over
// every picture.
int GroundView::ItemAt(int x, int y) {
	const Sprite::Box inside = Inside();
	auto within = [x, y](const Sprite::Box& box) {
		return x >= box.left && x <= box.right && y >= box.top && y <= box.bottom;
	};
	if (!within(inside) || ground.spots.size() != items.size())
		return -1;
	for (size_t i = 0; i < items.size(); i++)
		if (!labels[i].text.empty() && within(LabelBox(i, inside)))
			return (int)i;
	for (size_t i = 0; i < items.size(); i++) {
		const int atX = inside.left + inside.Width() / 2 + ground.spots[i].x;
		const int atY = OriginY(inside) + ground.spots[i].y;
		const Sprite::Box box = PictureBox(items[i].picture);
		if (within(Sprite::Box(atX + box.left, atY + box.top, atX + box.right, atY + box.bottom)))
			return (int)i;
	}
	return -1;
}

unsigned int GroundView::BarLeft() {
	return GetX() + xSize - Scrollbar::Width();
}

unsigned int GroundView::ThumbHeight() {
	const unsigned int total = (unsigned int)ground.rows.size();
	return Scrollbar::ThumbHeight(ySize, total - MostFirst(Inside().Height()), total, GV_THUMB_LEAST);
}

unsigned int GroundView::ThumbTop() {
	return Scrollbar::ThumbTop(GetY(), ySize, ThumbHeight(), firstRow, MostFirst(Inside().Height()));
}

void GroundView::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const Sprite::Box inside = Inside();
	if (inside.Width() <= 2 * GV_EDGE_CLEAR || inside.Height() <= 0) {
		Unlock();
		return;
	}
	if (laidFor != (unsigned int)inside.Width()) {
		laidFor = (unsigned int)inside.Width();
		LayItems(inside.Width());
	}
	const unsigned int most = MostFirst(inside.Height());
	if (dragging)
		firstRow = Scrollbar::ScrollForThumbTop(Hook::GetMouseY() - grabbedAt - (int)GetY(),
			ySize - ThumbHeight(), most);
	firstRow = (std::min)(firstRow, most);

	Boxhook::Draw(inside.left, inside.top, inside.Width(), inside.Height(), Tokens::Fill::Base,
		BTNormal);
	const int middle = inside.left + inside.Width() / 2, origin = OriginY(inside);
	MapScene::Star().Draw(middle, inside.top + inside.Height() / 2, 0, LookedAt(inside), inside);

	// The rows that are wholly in view, since a label cannot be drawn in part.
	size_t from = 0;
	while (from < items.size() && ground.spots[from].y < ground.rows[firstRow])
		from++;
	size_t to = from;
	for (unsigned int row = firstRow; row < ground.rows.size(); row++) {
		if (row > firstRow && origin + RowFoot(row) > inside.bottom + 1)
			break;
		while (to < items.size() && ground.spots[to].y <= RowFoot(row))
			to++;
	}
	for (size_t i = from; i < to; i++)
		if (const GroundSprite* sprite = GroundSprite::Find(items[i].picture))
			sprite->Draw(middle + ground.spots[i].x, origin + ground.spots[i].y, inside);

	const int lit = onPicked && IsHovered() ? ItemAt(Hook::GetMouseX(), Hook::GetMouseY()) : -1;
	const DWORD font = D2WIN_SetTextSize(GV_LABEL_FONT);
	for (size_t i = from; i < to; i++) {
		if (labels[i].text.empty())
			continue;
		const Sprite::Box box = LabelBox(i, inside);
#ifdef BH_AGENT
		Agent::DrawLog::Text(box.left + GV_LABEL_WIDER / 2, box.bottom, box.Width() - GV_LABEL_WIDER,
			GV_LABEL_FONT, items[i].color, labels[i].text);
#endif
		D2WIN_DrawRectText(labels[i].text.c_str(), box.left, box.bottom,
			lit == (int)i ? Tokens::Fill::Selection : Tokens::Fill::Base,
			lit == (int)i ? GV_LABEL_LIT_TRANS : GV_LABEL_TRANS, items[i].color);
	}
	D2WIN_SetTextSize(font);

	Framehook::DrawEdge(inside.left - 1, inside.top - 1, inside.Width() + 2, inside.Height() + 2,
		Tokens::Fill::Rule);
	if (mapped)
		LookTile::DrawMap((int)GetX(), (int)GetY(), (int)ySize, marker, Tokens::Fill::Rule);
	if (gutter && most > 0)
		Scrollbar::Draw(BarLeft(), GetY(), ySize, ThumbTop(), ThumbHeight(), dragging ||
			Scrollbar::InBar(Hook::GetMouseX(), Hook::GetMouseY(), BarLeft(), GetY(), ySize));
	Unlock();
}

bool GroundView::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!IsActive())
		return false;
	if (up && dragging) {
		dragging = false;
		return true;
	}
	if (!InRange(x, y))
		return false;
	Lock();
	if (gutter && MostFirst(Inside().Height()) > 0 &&
			Scrollbar::InBar(x, y, BarLeft(), GetY(), ySize)) {
		if (!up) {
			// Off the thumb, the rail has it jump there and be held by its middle.
			const unsigned int top = ThumbTop(), height = ThumbHeight();
			grabbedAt = y < top || y > top + height ? (int)height / 2 : (int)(y - top);
			dragging = true;
		}
	} else if (up && onPicked) {
		const int at = ItemAt((int)x, (int)y);
		if (at >= 0) {
			const std::function<void(int)> handler = onPicked;
			const int id = items[at].id;
			Post([handler, id]() { handler(id); });
		}
	}
	Unlock();
	return true;
}

bool GroundView::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!IsActive() || !InRange(x, y))
		return false;
	Lock();
	const int most = (int)MostFirst(Inside().Height());
	firstRow = (unsigned int)(std::max)(0, (std::min)(most, (int)firstRow - notches));
	Unlock();
	return most > 0;
}
