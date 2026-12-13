#include "TestBoard.h"
#include <algorithm>
#include "FormPage.h"
#include "../../Drawing/Atoms/Texthook/Texthook.h"
#include "../../Drawing/Layout/Columns.h"
#include "../../Drawing/Layout/Flexhook.h"

using namespace Drawing;

// Across an item's line, the name, then its look; and under it, the gap to the
// next.
#define TB_NAME_PERCENT		40
#define TB_NAME_LEAST		110
#define TB_NAME_MOST		190
#define TB_NAME_GAP			Tokens::Space::S
#define TB_TILE_GAP			Tokens::Space::XXS

// The least a line is laid in with another beside it, and between the two.
#define TB_COLUMN_LEAST		350
#define TB_COLUMN_GAP		Tokens::Space::XL
#define TB_COLUMNS			2

#define TB_SECTION_GAP		Tokens::Space::M

class TestBoard::Tile : public Hook {
	private:
		TestCard card;					// with no id for a place with no item in it
		unsigned int xSize;
		// The name and the look, cut to the width they were last fitted to.
		std::string name;
		std::vector<std::string> lines;
		unsigned int fittedTo;

		int NameWidth() const {
			return Columns::Side((int)xSize, TB_NAME_PERCENT, TB_NAME_LEAST, TB_NAME_MOST);
		};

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
		unsigned int GetYSize() { return LookTile::HeightOf(card.look); };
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

void TestBoard::Tile::OnDraw() {
	const int nameWidth = NameWidth();
	const int lookAt = nameWidth + TB_NAME_GAP;
	if (!IsActive() || card.id < 0 || (int)xSize <= lookAt)
		return;
	const bool hovered = IsHovered();

	Lock();
	if (fittedTo != xSize) {
		fittedTo = xSize;
		name = Texthook::Fit(card.name, nameWidth, Tokens::Type::Body);
		lines = LookTile::Fit(card.look, (int)xSize - lookAt);
	}
	const int left = (int)GetX(), top = (int)GetY();
	Texthook::Draw(left, top + (int)LookTile::LabelInset(), None, Tokens::Type::Body, hovered ? Tokens::Text::ActionHover : Tokens::Text::Action, "%s",
		name.c_str());
	LookTile::Draw(left + lookAt, top, (int)xSize - lookAt, card.look, lines,
		hovered ? Tokens::Fill::Mark : Tokens::Fill::Rule);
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
	for (const TestSection& section : sections) {
		key += section.title + std::to_string(section.cards.size()) + "/";
		for (const TestCard& card : section.cards)
			key += std::to_string(LookTile::HeightOf(card.look)) + ",";
	}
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
