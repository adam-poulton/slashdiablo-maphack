#include "BestiaryView.h"
#include <algorithm>
#include <set>
#include "../../Drawing/Atoms/UnitSprite/MonsterSprite.h"

using namespace Bestiary;
using namespace Drawing;

// Between two columns of figures.
#define BV_COLUMN_GAP		Tokens::Space::S

// Under the picture, and how much of it is scrolled at a time, which is a row.
#define BV_PICTURE_GAP		Tokens::Space::S
#define BV_PICTURE_BAND		BestiaryView::Page::RowHeight

#define BV_FONT				Tokens::Type::Body

namespace BestiaryView {

const char* const ElementHeads[ElementCount] = { "Fi", "Co", "Li", "Po", "Ma", "Ph" };

// Between the two sides of the resistances written out.
#define BV_SIDE_GAP			Tokens::Space::XL

const char* const KindHeadings[KindCount] = { "Bosses", "Super uniques", "Monsters" };

TextColor NameColor(const Monster& monster) {
	return monster.kind == Base ? Tokens::Text::Body : Gold;
}

TextColor ElementColor(Element element) {
	switch (element) {
		case Fire:		return Red;
		case Cold:		return Blue;
		case Lightning:	return Yellow;
		case Poison:	return Green;
		case Magic:		return Purple;
		default:		return Orange;
	}
}

Cell ResistCell(int resist, Element element) {
	Cell cell;
	cell.text = std::to_string(resist);
	cell.color = resist >= Immune ? ElementColor(element) :
		resist == 0 ? Tokens::Text::Muted : Tokens::Text::Body;
	return cell;
}

Cell ImmuneCell(int count, Element element) {
	Cell cell;
	cell.text = std::to_string(count);
	cell.color = count > 0 ? ElementColor(element) : Tokens::Text::Muted;
	return cell;
}

unsigned int TextWidth(const std::string& text) {
	return (unsigned int)Texthook::GetTextSize(text, BV_FONT).x;
}

namespace {

unsigned int WidestHeading() {
	unsigned int widest = 0;
	for (int each = 0; each < ElementCount; each++)
		widest = (std::max)(widest, TextWidth(ElementHeads[each]));
	return widest;
}

// Every resistance the book holds, once each.
const std::set<int>& ResistsHeld() {
	static std::set<int> held;
	if (held.empty()) {
		for (const Monster& monster : All().monsters) {
			for (const Form& form : monster.forms)
				held.insert(form.resists, form.resists + ElementCount);
		}
	}
	return held;
}

}	// namespace

unsigned int ResistColumnWidth() {
	unsigned int widest = WidestHeading();
	for (int resist : ResistsHeld())
		widest = (std::max)(widest, TextWidth(std::to_string(resist)));
	return widest;
}

// An area's own lists hold 25 kinds of monster at most.
unsigned int ImmuneColumnWidth() {
	return (std::max)(WidestHeading(), TextWidth("00"));
}

ListColumn ElementColumn(Element element, unsigned int width, unsigned int gap) {
	ListColumn column(ElementHeads[element], width, 0, gap, Tokens::Text::Body);
	column.headerColor = ElementColor(element);
	return column;
}

Segmentedhook* AddDifficulty(Flexhook* toolbar, unsigned int* difficulty) {
	std::vector<std::string> names(DifficultyNames, DifficultyNames + DifficultyCount);
	return toolbar->Add(new Segmentedhook(toolbar->GetContent(), 0, 0, difficulty, names));
}

bool ListKey(Listhook* list, bool up, BYTE key) {
	switch (key) {
		// The selection ends on the heading rather than being let go of, so folding
		// and unfolding are both reachable from wherever the last press left it.
		case VK_LEFT:
		case VK_RIGHT: {
			if (up)
				return true;

			int row = list->GetSelectedRow();
			int group = list->GetGroupRowFor(row);
			if (group < 0)
				return true;

			if (key == VK_LEFT) {
				list->SetSelectedRow(group);
				list->SetGroupFolded(group, true);
			} else if (row != group) {
				// Already under the heading, so there is nowhere further in to go.
			} else if (list->IsGroupFolded(group)) {
				list->SetGroupFolded(group, false);
			} else {
				list->MoveSelection(1);
			}
			return true;
		}

		case VK_UP:
		case VK_DOWN:
		case VK_PRIOR:
		case VK_NEXT:
		case VK_HOME:
		case VK_END: {
			if (up)
				return true;

			// A screenful less one row, so the row being read stays on screen.
			int visible = (int)list->GetVisibleRows();
			int step = (visible > 1) ? (visible - 1) : 1;
			int count = (int)list->GetRowCount();
			switch (key) {
				case VK_UP:		list->MoveSelection(-1); break;
				case VK_DOWN:	list->MoveSelection(1); break;
				case VK_PRIOR:	list->MoveSelection(-step); break;
				case VK_NEXT:	list->MoveSelection(step); break;
				case VK_HOME:	list->SetSelectedRow(0); break;
				case VK_END:	list->SetSelectedRow(count - 1); break;
			}
			return true;
		}
	}
	return false;
}

void Reveal(Listhook* list, int row) {
	int group = list->GetGroupRowFor(row);
	if (group >= 0 && list->IsGroupFolded(group))
		list->SetGroupFolded(group, false);
	list->SetSelectedRow(row);
}

void RestingPointer::Rest() {
	x = Hook::GetMouseX();
	y = Hook::GetMouseY();
	resting = true;
}

bool RestingPointer::IsResting() {
	if (resting && (x != (int)Hook::GetMouseX() || y != (int)Hook::GetMouseY()))
		resting = false;
	return resting;
}

namespace {

// The monster in the docked pane, shown a band at a time as the pane scrolls.
// It is as wide as the pane, with the monster in the middle of it, and one
// wider than the pane loses the same from both sides.
class SpritePicture : public Hook, public Banded {
	private:
		Sprite::Look look;
		unsigned int room, spriteWidth, height;
		unsigned int firstBand, bandCount;

	public:
		SpritePicture(HookGroup* group, const Sprite::Look& look, const MonsterSprite& sprite,
				unsigned int room) :
			Hook(group, 0, 0), look(look), room(room), spriteWidth(sprite.GetXSize()),
			height(sprite.GetYSize()), firstBand(0), bandCount(0) {};

		unsigned int GetXSize() { return room; };
		unsigned int GetYSize() { return height; };

		unsigned int GetBandCount() { return (height + BV_PICTURE_BAND - 1) / BV_PICTURE_BAND; };
		unsigned int GetBandHeight(unsigned int band) {
			unsigned int above = band * BV_PICTURE_BAND;
			return above < height ? (std::min)((unsigned int)BV_PICTURE_BAND, height - above) : 0;
		};
		void ShowBands(unsigned int first, unsigned int count) {
			firstBand = first;
			bandCount = count;
		};

		// The sprite is asked for each frame, as the cache it is kept in may have
		// let go of it since.
		void OnDraw() {
			if (!IsActive())
				return;
			const MonsterSprite* sprite = MonsterSprite::Find(look);
			if (!sprite)
				return;
			const int left = (int)GetX();
			sprite->Draw(left + ((int)room - (int)spriteWidth) / 2, (int)GetY(),
				firstBand * BV_PICTURE_BAND, bandCount * BV_PICTURE_BAND, left,
				left + (int)room - 1);
		};
};

}	// namespace

void Page::Picture(const Sprite::Look& look) {
	const MonsterSprite* sprite = MonsterSprite::Find(look);
	if (!sprite || sprite->GetYSize() == 0)
		return;
	SpritePicture* picture = new SpritePicture(pane->GetContent(), look, *sprite, width);
	pane->AddBanded(picture, picture);
	pane->AddRow(BV_PICTURE_GAP);
}

Texthook* Page::Put(unsigned int row, unsigned int x, const std::string& text, TextColor color) {
	Texthook* hook = new Texthook(pane->GetContent(), x, pane->GetRowY(row), "%s", text.c_str());
	hook->SetColor(color);
	pane->AddToRow(row, hook);
	return hook;
}

void Page::Centred(const std::string& text, TextColor color) {
	for (const std::string& piece : Texthook::WrapBalanced(text, width, BV_FONT)) {
		unsigned int row = pane->AddRow(LineHeight);
		unsigned int pieceWidth = TextWidth(piece);
		Put(row, width > pieceWidth ? (width - pieceWidth) / 2 : 0, piece, color);
	}
}

void Page::CentredLink(const std::string& before, const std::string& link,
		std::function<void()> onClick) {
	const unsigned int lead = TextWidth(before);
	const unsigned int room = width > lead ? width - lead : 0;
	const std::string shown = Texthook::Fit(link, room, BV_FONT);
	const unsigned int both = lead + TextWidth(shown);
	const unsigned int x = width > both ? (width - both) / 2 : 0;

	unsigned int row = pane->AddRow(LineHeight);
	Put(row, x, before, Tokens::Text::Muted);
	Link(row, x + lead, shown, room, onClick);
}

void Page::Gap(unsigned int height) {
	pane->AddRow(height);
}

unsigned int Page::Row() {
	return pane->AddRow(RowHeight);
}

Texthook* Page::Left(unsigned int row, unsigned int x, const std::string& text, TextColor color,
		unsigned int room) {
	return Put(row, x, room ? Texthook::Fit(text, room, BV_FONT) : text, color);
}

Texthook* Page::Right(unsigned int row, unsigned int right, const std::string& text,
		TextColor color) {
	unsigned int textWidth = TextWidth(text);
	return Put(row, right > textWidth ? right - textWidth : 0, text, color);
}

Texthook* Page::Link(unsigned int row, unsigned int x, const std::string& text, unsigned int room,
		std::function<void()> onClick) {
	Texthook* hook = Put(row, x, Texthook::Fit(text, room, BV_FONT), Tokens::Text::Action);
	hook->SetHoverColor(Tokens::Text::ActionHover);
	hook->SetOnClick(onClick);
	return hook;
}

void Page::Fact(const std::string& label, const std::string& value) {
	unsigned int row = Row();
	Left(row, 0, label, Tokens::Text::Label);
	Right(row, width, value, Tokens::Text::Body);
}

void Page::ResistFacts(const int* resists) {
	const unsigned int half = ElementCount / 2;
	const unsigned int side = width > BV_SIDE_GAP ? (width - BV_SIDE_GAP) / 2 : 0;
	for (unsigned int line = 0; line < half; line++) {
		unsigned int row = Row();
		for (unsigned int each : { line, line + half }) {
			const unsigned int left = each < half ? 0 : width - side;
			Cell cell = ResistCell(resists[each], (Element)each);
			Left(row, left, ElementNames[each], ElementColor((Element)each));
			Right(row, left + side, cell.text, cell.color);
		}
	}
}

ElementColumns Page::Columns(unsigned int columnWidth) const {
	const unsigned int pitch = columnWidth + BV_COLUMN_GAP;
	ElementColumns columns;
	for (unsigned int each = 0; each < ElementCount; each++) {
		unsigned int after = (ElementCount - 1 - each) * pitch;
		columns.right[each] = width > after ? width - after : 0;
	}
	unsigned int taken = ElementCount * pitch;
	columns.left = width > taken ? width - taken : 0;
	return columns;
}

void Page::ElementHeadings(unsigned int row, const ElementColumns& columns) {
	for (int each = 0; each < ElementCount; each++)
		Right(row, columns.right[each], ElementHeads[each], ElementColor((Element)each));
}

void Page::Resists(unsigned int row, const ElementColumns& columns, const int* resists) {
	for (int each = 0; each < ElementCount; each++) {
		Cell cell = ResistCell(resists[each], (Element)each);
		Right(row, columns.right[each], cell.text, cell.color);
	}
}

void Page::Immunities(unsigned int row, const ElementColumns& columns, const int* counts) {
	for (int each = 0; each < ElementCount; each++) {
		Cell cell = ImmuneCell(counts[each], (Element)each);
		Right(row, columns.right[each], cell.text, cell.color);
	}
}

}
