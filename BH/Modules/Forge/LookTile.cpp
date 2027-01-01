#include "LookTile.h"
#include <algorithm>
#include "GroundLines.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Atoms/Framehook/Framehook.h"
#include "../../Drawing/Atoms/Linehook/Linehook.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"

using namespace Drawing;

// A box of one line, and the pitch of each line more, which is the game's own
// on the ground.
#define LT_HEIGHT			24
#define LT_LINE				(BodyTextHeight + Tokens::Space::S)

// The map's box, with room ahead of the marker for the line that runs to it.
#define LT_MAP_WIDTH		52
#define LT_MARKER_RIGHT		16
#define LT_LINE_INSET		4
#define LT_NONE_HALF		4
#define LT_TEXT_PAD			Tokens::Space::S

namespace {
	// Where the ground's box starts: the two boxes share an edge.
	int GroundAt(const LookTile::Look& look) {
		return look.mapped ? LT_MAP_WIDTH - 1 : 0;
	}

	void DrawMarker(int left, int top, int height, const MapIconStyle& marker) {
		const int centreY = top + height / 2;
		if (!marker.Draws()) {
			Boxhook::Draw(left + LT_MAP_WIDTH / 2 - LT_NONE_HALF, centreY, 2 * LT_NONE_HALF + 1, 1,
				Tokens::Fill::Mark, BTNormal);
			return;
		}
		const int centreX = left + LT_MAP_WIDTH - LT_MARKER_RIGHT;
		if (marker.line)
			Linehook::Draw(left + LT_LINE_INSET, top + height - LT_LINE_INSET, centreX, centreY,
				marker.lineColor, marker.lineOpacity);
		MapIcon::Draw(marker.Icon(), marker.size, centreX, centreY, marker.Look());
	}
}

int LookTile::MapWidth() {
	return LT_MAP_WIDTH;
}

void LookTile::DrawMap(int left, int top, int height, const MapIconStyle& marker,
		unsigned int edge) {
	Boxhook::Draw(left, top, LT_MAP_WIDTH, height, Tokens::Fill::Base, BTNormal);
	Framehook::DrawEdge(left, top, LT_MAP_WIDTH, height, edge);
	DrawMarker(left, top, height, marker);
}

unsigned int LookTile::HeightOf(const Look& look) {
	return LT_HEIGHT + LT_LINE * (unsigned int)std::count(look.label.begin(), look.label.end(), '\n');
}

std::vector<std::string> LookTile::Fit(const Look& look, int width) {
	const int room = (std::max)(0, width - GroundAt(look) - 2 * LT_TEXT_PAD);
	std::vector<std::string> lines = GroundLines::Stack(look.label);
	for (std::string& line : lines)
		line = Texthook::Fit(line, (unsigned int)room, Tokens::Type::Body);
	return lines;
}

void LookTile::Draw(int left, int top, int width, const Look& look,
		const std::vector<std::string>& lines, unsigned int edge) {
	const int groundLeft = left + GroundAt(look);
	const int groundWidth = left + width - groundLeft;
	if (groundWidth <= 2 * LT_TEXT_PAD)
		return;
	const int height = (int)HeightOf(look);

	Boxhook::Draw(left, top, width, height, Tokens::Fill::Base, BTNormal);
	if (look.mapped)
		DrawMap(left, top, height, look.marker, edge);
	Framehook::DrawEdge(groundLeft, top, groundWidth, height, edge);

	const int textTop = top + (int)TextInset(Tokens::Type::Body, LT_HEIGHT);
	for (size_t i = 0; i < lines.size(); i++)
		Texthook::Draw(groundLeft + LT_TEXT_PAD, textTop + (int)i * LT_LINE, None,
			Tokens::Type::Body, look.color, "%s", lines[i].c_str());
}

LookTile::LookTile(HookGroup* group) : Hook(group, 0, 0), xSize(0), fittedTo(0) {}

// The lines are fitted again only where the text has changed, as a marker does
// not move them.
void LookTile::SetLook(const Look& shown) {
	Lock();
	if (shown.label != look.label || shown.mapped != look.mapped)
		fittedTo = 0;
	look = shown;
	Unlock();
}

unsigned int LookTile::LabelInset() {
	return TextInset(Tokens::Type::Body, LT_HEIGHT);
}

void LookTile::Resize(unsigned int width, unsigned int height) {
	Lock();
	xSize = width;
	Unlock();
}

void LookTile::OnDraw() {
	if (!IsActive() || xSize == 0)
		return;
	Lock();
	if (fittedTo != xSize) {
		fittedTo = xSize;
		lines = Fit(look, (int)xSize);
	}
	Draw((int)GetX(), (int)GetY(), (int)xSize, look, lines, Tokens::Fill::Rule);
	Unlock();
}
