#include "PlacedHud.h"
#include <algorithm>
#include "../../BH.h"
#include "../../Constants.h"
#include "../../D2Ptrs.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/Opacity/Opacity.h"

using namespace Drawing;
using namespace HudBlock;

namespace {
	// How a split stands is said by its colour, whatever the rest is written in.
	TextColor ColorOf(Tone tone, const HudStyle::Style& style) {
		switch (tone) {
			case ToneValue:		return HudStyle::ColorOf(style.valueColor);
			case ToneAhead:		return Green;
			case ToneBehind:	return Red;
			case ToneBest:		return Gold;
			default:			return HudStyle::ColorOf(style.labelColor);
		}
	}

	// The outline of a HUD being placed, and what is written by it, in a font of
	// its own whatever the HUD is in, and the gap to it.
	const unsigned int kOutlineColor = Tokens::Fill::Accent;
	const unsigned int kHintFont = Tokens::Type::Caption;
	const int kHintGap = 5;
	const char* const kHint = "Drag to move, wheel to change view, Escape when done";

	// The game's own panels: on the left half of the screen, and on the right.
	const DWORD kLeftPanels[] = { UI_CHARACTER, UI_QUEST, UI_NPCSHOP, UI_STASH, UI_CUBE,
		UI_TRADE, UI_WPMENU, UI_PARTY, UI_MERC };
	const DWORD kRightPanels[] = { UI_INVENTORY, UI_SKILLTREE };

	template <size_t N>
	bool AnyOpen(const DWORD (&panels)[N]) {
		for (DWORD panel : panels) {
			if (D2CLIENT_GetUIState(panel))
				return true;
		}
		return false;
	}

	// The frame behind the HUD is drawn one pixel outside the block on every
	// side, so the block is placed on a canvas that much smaller all round.
	const int kFrameEdge = 1;

	Size Canvas() {
		return { (int)Hook::GetScreenWidth(), (int)Hook::GetScreenHeight() };
	}

	Size Placeable() {
		const Size canvas = Canvas();
		return { canvas.width - 2 * kFrameEdge, canvas.height - 2 * kFrameEdge };
	}

	std::string IniPath() {
		return BH::path + "UI.ini";
	}
}

PlacedHud::PlacedHud(const char* section, const Place& unmoved) : section(section),
	unmoved(unmoved), handle(NULL), viewSteps(0), place(unmoved), at({ 0, 0 }),
	size({ 0, 0 }), placing(false), dragging(false), grabbed({ 0, 0 }) {}

// Read as text: a distance from the middle can be negative, which the integer
// read does not promise to give back.
int PlacedHud::StoredInt(const char* key, int otherwise) const {
	char text[32];
	GetPrivateProfileString(section, key, "", text, sizeof(text), IniPath().c_str());
	return text[0] ? atoi(text) : otherwise;
}

Side PlacedHud::StoredSide(const char* key, Side otherwise) const {
	const int stored = StoredInt(key, otherwise);
	return stored >= SideNear && stored <= SideFar ? (Side)stored : otherwise;
}

void PlacedHud::Load() {
	if (!handle)
		handle = new Handle(this);

	place.across = StoredSide("Across", unmoved.across);
	place.down = StoredSide("Down", unmoved.down);
	place.x = StoredInt("X", unmoved.x);
	place.y = StoredInt("Y", unmoved.y);
}

void PlacedHud::Save() {
	const std::string path = IniPath();
	WritePrivateProfileString(section, "Across", std::to_string((int)place.across).c_str(), path.c_str());
	WritePrivateProfileString(section, "Down", std::to_string((int)place.down).c_str(), path.c_str());
	WritePrivateProfileString(section, "X", std::to_string(place.x).c_str(), path.c_str());
	WritePrivateProfileString(section, "Y", std::to_string(place.y).c_str(), path.c_str());
}

int PlacedHud::TakeViewSteps() {
	const int steps = viewSteps;
	viewSteps = 0;
	return steps;
}

void PlacedHud::SetBeingPlaced(bool place) {
	if (placing == place || !handle)
		return;
	placing = place;
	handle->SetActive(place);
	if (!place && dragging) {
		dragging = false;
		Save();
	}
}

// Keeps the corner that was taken hold of under the cursor.
void PlacedHud::Follow() {
	const Size within = Placeable();
	const Point corner = {
		(std::max)(0, (std::min)(Hook::GetMouseX() - grabbed.x - kFrameEdge, within.width - size.width)),
		(std::max)(0, (std::min)(Hook::GetMouseY() - grabbed.y - kFrameEdge, within.height - size.height)),
	};
	place = PlaceOf(corner, size, within);
}

Block PlacedHud::Arrange(const std::vector<Section>& sections, const HudStyle::Style& style) {
	const unsigned int font = HudStyle::FontOf(style.textSize, style.minimapFont);
	Metrics metrics = HudStyle::MetricsOf(style.textSize);
	metrics.width = [font](const std::string& text) {
		return (int)Texthook::GetTextSize(text, font).x;
	};
	return ArrangeSections(sections, metrics);
}

void PlacedHud::DrawBlock(const Block& block, int x, int y, const HudStyle::Style& style) {
	if (block.cells.empty())
		return;
	if (style.background > 0) {
		// The fill is inside the border and not under it, which would make a
		// see-through border more solid than the fill.
		const BoxTrans trans = (BoxTrans)Opacity::BoxMode(style.background, BTNormal);
		Boxhook::Draw(x + 1, y + 1, block.size.width - 2, block.size.height - 2,
			style.backgroundColor, trans);
		Framehook::DrawEdge(x, y, block.size.width, block.size.height, style.borderColor, trans);
	}
	const unsigned int font = HudStyle::FontOf(style.textSize, style.minimapFont);
	const int textTop = y + HudStyle::TextDropOf(style.textSize, style.minimapFont);
	const unsigned int step = HudStyle::RainbowStep(GetTickCount64());
	for (const Placed& cell : block.cells) {
		const bool rainbow = cell.tone == ToneValue && style.valueColor == HudStyle::Rainbow;
		Texthook::Draw(x + cell.at.x, textTop + cell.at.y, None, font, ColorOf(cell.tone, style),
			"%s", rainbow ? HudStyle::RainbowText(cell.text, step).c_str() : cell.text.c_str());
	}
}

void PlacedHud::Draw(const std::vector<Section>& sections, const HudStyle::Style& style) {
	const Block block = Arrange(sections, style);
	if (block.cells.empty()) {
		size = { 0, 0 };
		return;
	}

	size = block.size;
	if (dragging)
		Follow();
	at = Resolve(place, Placeable(), size);
	at.x += kFrameEdge;
	at.y += kFrameEdge;
	if (handle) {
		handle->SetBaseX(at.x);
		handle->SetBaseY(at.y);
	}

	// Shown wherever it is while it is being placed, so that it can be found.
	if (!placing && UnderPanel(at, size, Canvas(), AnyOpen(kLeftPanels),
			AnyOpen(kRightPanels)))
		return;

	DrawBlock(block, at.x, at.y, style);
}

void PlacedHud::DrawOutline() {
	if (size.width <= 0 || size.height <= 0)
		return;
	const unsigned int x = at.x, y = at.y, width = size.width, height = size.height;
	Framehook::DrawEdge(x, y, width, height, kOutlineColor);

	// Under the HUD, or over it where there is no room under, and kept on the
	// canvas at either end.
	const int hintWidth = (int)Texthook::GetTextSize(kHint, kHintFont).x;
	const int hintHeight = (int)BaselineOffset(kHintFont);
	const int canvasWidth = (int)Hook::GetScreenWidth();
	const int canvasHeight = (int)Hook::GetScreenHeight();
	int hintY = at.y + size.height + kHintGap;
	if (hintY + hintHeight > canvasHeight)
		hintY = at.y - kHintGap - hintHeight;
	const int hintX = (std::max)(0, (std::min)(at.x + (size.width - hintWidth) / 2,
		canvasWidth - hintWidth));
	Texthook::Draw(hintX, hintY, None, kHintFont, Gold, "%s", kHint);
}

PlacedHud::Handle::Handle(PlacedHud* hud) : Hook(InGame, 0, 0), hud(hud) {
	SetActive(false);
}

unsigned int PlacedHud::Handle::GetXSize() {
	return hud->size.width;
}

unsigned int PlacedHud::Handle::GetYSize() {
	return hud->size.height;
}

void PlacedHud::Handle::OnDraw() {
	if (IsActive())
		hud->DrawOutline();
}

bool PlacedHud::Handle::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (up) {
		if (!hud->dragging)
			return false;
		hud->dragging = false;
		hud->Save();
		return true;
	}
	if (!InRange(x, y))
		return false;
	hud->dragging = true;
	hud->grabbed = { (int)x - hud->at.x, (int)y - hud->at.y };
	return true;
}

bool PlacedHud::Handle::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	// Towards the user is on to the next view, as it is down a list.
	hud->viewSteps += notches > 0 ? -1 : 1;
	return true;
}

bool PlacedHud::Handle::OnKey(bool up, BYTE key, LPARAM lParam) {
	if (key != VK_ESCAPE)
		return false;
	// Ended on the release, so that the press that ends it is not also a press
	// the game opens its menu on.
	if (up)
		hud->SetBeingPlaced(false);
	return true;
}
