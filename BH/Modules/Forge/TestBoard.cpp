#include "TestBoard.h"
#include <algorithm>
#include "ForgeControls.h"
#include "FormPage.h"
#include "../../Drawing/Atoms/Boxhook/Boxhook.h"
#include "../../Drawing/Atoms/Framehook/Framehook.h"
#include "../../Drawing/Atoms/Linehook/Linehook.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/Layout/Columns.h"

using namespace Drawing;

// An item's line: tall enough for the largest marker in its box, with the next
// line clear of it.
#define TB_TILE_HEIGHT		24
#define TB_TILE_GAP			Tokens::Space::XXS

// Across it, the name, then the two boxes: the map's, with room ahead of the
// marker for the line that runs to it, and the ground's.
#define TB_NAME_PERCENT		40
#define TB_NAME_LEAST		110
#define TB_NAME_MOST		190
#define TB_NAME_GAP			Tokens::Space::S
#define TB_MAP_WIDTH		52
#define TB_MARKER_RIGHT		16
#define TB_LINE_INSET		4
#define TB_NONE_HALF		4
#define TB_LABEL_PAD		Tokens::Space::S

// The least a line is laid in with another beside it, and between the two.
#define TB_COLUMN_LEAST		350
#define TB_COLUMN_GAP		Tokens::Space::XL
#define TB_COLUMNS			2

#define TB_SECTION_GAP		Tokens::Space::M

class TestBoard::Tile : public Hook {
	private:
		TestCard card;					// with no id for a place with no item in it
		unsigned int xSize;
		std::string name, label;		// cut to the width they were last fitted to
		unsigned int fittedTo;

		int NameWidth() const {
			return Columns::Side((int)xSize, TB_NAME_PERCENT, TB_NAME_LEAST, TB_NAME_MOST);
		};
		void DrawMarker(int left, int top);

	public:
		Tile(HookGroup* group, std::function<void(int)> picked) :
				Hook(group, 0, 0), xSize(0), fittedTo(0) {
			SetOnClick([this, picked]() { picked(card.id); });
		};

		void SetCard(const TestCard& shown) {
			Lock();
			card = shown;
			fittedTo = 0;
			Unlock();
		};

		unsigned int GetXSize() { return xSize; };
		unsigned int GetYSize() { return TB_TILE_HEIGHT; };
		unsigned int GetNaturalXSize() { return 0; };
		void Resize(unsigned int width, unsigned int height) {
			Lock();
			xSize = width;
			Unlock();
		};

		bool OnLeftClick(bool up, unsigned int x, unsigned int y) {
			if (card.id < 0 || !InRange(x, y))
				return false;
			if (up)
				Clicked();
			return true;
		};

		void OnDraw();
};

// The marker life size, with its line running in to it from the bottom left as
// it does from a player standing there.
void TestBoard::Tile::DrawMarker(int left, int top) {
	const int centreY = top + TB_TILE_HEIGHT / 2;
	if (!card.marker.Draws()) {
		Boxhook::Draw(left + TB_MAP_WIDTH / 2 - TB_NONE_HALF, centreY, 2 * TB_NONE_HALF + 1, 1,
			Tokens::Fill::Mark, BTNormal);
		return;
	}
	const int centreX = left + TB_MAP_WIDTH - TB_MARKER_RIGHT;
	if (card.marker.line)
		Linehook::Draw(left + TB_LINE_INSET, top + TB_TILE_HEIGHT - TB_LINE_INSET, centreX, centreY,
			card.marker.lineColor, card.marker.lineOpacity);
	MapIcon::Draw(card.marker.Icon(), card.marker.size, centreX, centreY, card.marker.Look());
}

void TestBoard::Tile::OnDraw() {
	const int nameWidth = NameWidth();
	const int groundAt = nameWidth + TB_NAME_GAP + TB_MAP_WIDTH - 1;	// the boxes share an edge
	const int groundWidth = (int)xSize - groundAt;
	if (!IsActive() || card.id < 0 || groundWidth <= 2 * TB_LABEL_PAD)
		return;
	const bool hovered = IsHovered();

	Lock();
	if (fittedTo != xSize) {
		fittedTo = xSize;
		name = Texthook::Fit(card.name, nameWidth, Tokens::Type::Body);
		label = ForgeControls::FitColoured(card.label, groundWidth - 2 * TB_LABEL_PAD);
	}
	const int left = (int)GetX(), top = (int)GetY();
	const int textTop = top + (int)TextInset(Tokens::Type::Body, TB_TILE_HEIGHT);
	const int mapLeft = left + nameWidth + TB_NAME_GAP, groundLeft = left + groundAt;

	Texthook::Draw(left, textTop, None, Tokens::Type::Body,
		hovered ? Tokens::Text::ActionHover : Tokens::Text::Action, "%s", name.c_str());
	Boxhook::Draw(mapLeft, top, left + (int)xSize - mapLeft, TB_TILE_HEIGHT, Tokens::Fill::Base,
		BTNormal);
	const int edge = hovered ? Tokens::Fill::Mark : Tokens::Fill::Rule;
	Framehook::DrawEdge(mapLeft, top, TB_MAP_WIDTH, TB_TILE_HEIGHT, edge);
	Framehook::DrawEdge(groundLeft, top, groundWidth, TB_TILE_HEIGHT, edge);
	DrawMarker(mapLeft, top);
	Texthook::Draw(groundLeft + TB_LABEL_PAD, textTop, None, Tokens::Type::Body, card.color, "%s",
		label.c_str());
	Unlock();
}

TestBoard::TestBoard(FormPage* page, std::function<void(int)> picked) :
		page(page), picked(picked), columns(1) {}

// The lines are made as they are first wanted, and kept.
TestBoard::Line& TestBoard::LineAt(size_t index) {
	while (lines.size() <= index) {
		Line made;
		made.row = page->MakeRow();
		made.row->SetGap(TB_COLUMN_GAP);
		made.row->SetPadding(0, 0, 0, TB_TILE_GAP);
		made.row->SetAlign(Flex::AlignStart);
		for (int i = 0; i < TB_COLUMNS; i++)
			made.tiles.push_back(made.row->Add(new Tile(made.row->GetContent(), picked),
				Flexhook::Rule::Grow()));
		lines.push_back(made);
	}
	return lines[index];
}

// Puts each item in its place, reading down the first column and then the next.
void TestBoard::Fill() {
	size_t line = 0;
	for (const TestSection& section : sections) {
		const size_t deep = (section.cards.size() + columns - 1) / columns;
		for (size_t i = 0; i < columns * deep; i++) {
			Tile* tile = LineAt(line + i % deep).tiles[i / deep];
			tile->SetCard(i < section.cards.size() ? section.cards[i] : TestCard());
		}
		line += deep;
	}
}

void TestBoard::Show(const std::vector<TestSection>& shown) {
	sections = shown;
	Fill();
}

std::string TestBoard::LayoutKey() const {
	std::string key;
	for (const TestSection& section : sections)
		key += section.title + std::to_string(section.cards.size()) + "/";
	return key;
}

void TestBoard::AddRows() {
	columns = (page->Width() + TB_COLUMN_GAP) / (TB_COLUMN_LEAST + TB_COLUMN_GAP) >= TB_COLUMNS ?
		TB_COLUMNS : 1;
	Fill();

	size_t line = 0;
	for (const TestSection& section : sections) {
		Heading& heading = headings[section.title];
		if (!heading.row)
			heading.row = page->MakeHeading(section.title, &heading.fold);
		if (line > 0)
			page->AddGap(TB_SECTION_GAP);
		page->BeginPart(heading.row, &heading.fold);

		const size_t deep = (section.cards.size() + columns - 1) / columns;
		for (size_t i = 0; i < deep; i++, line++) {
			std::vector<Tile*>& tiles = lines[line].tiles;
			for (size_t column = 0; column < tiles.size(); column++)
				tiles[column]->SetActive(column < columns);
			page->Add(lines[line].row);
		}
		page->EndPart();
	}
}
