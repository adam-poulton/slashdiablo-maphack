#include "Submenu.h"
#include <algorithm>
#include "../ListTree.h"
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Atoms/Framehook/Framehook.h"
#include "../Atoms/Scrollbar/Scrollbar.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Texthook/TextMetrics.h"
#include "Popups.h"

using namespace Drawing;

#define SUBMENU_THUMB_MIN	8

// The options' names start where the text in the box over them does.
#define SUBMENU_TEXT_LEFT	(SUBMENU_PADDING + INPUT_PADDING_X)

Submenu::Submenu(HookVisibility screen) : screen(screen), open(false), x(0), y(0), width(0), rows(0),
		first(0), pressed(-1), keyed(-1), pressedSearch(false), dragging(false), grabOffset(0) {
	search = new Inputhook(this, SUBMENU_PADDING, SUBMENU_PADDING, 0, "");
}

Submenu::~Submenu() {
	delete search;
}

void Submenu::Open(const MenuPlace::Rect& menu, unsigned int rowTop,
		const std::vector<std::string>& choices, const std::string& searchHint,
		const std::string& none) {
	options = choices;
	noneText = none;
	rows = (std::min)((unsigned int)(std::max)(options.size(), (size_t)1), (unsigned int)SUBMENU_ROWS);
	first = 0;
	pressed = -1;
	pressedSearch = dragging = false;

	unsigned int widest = (std::max)((unsigned int)Texthook::GetTextSize(searchHint, Tokens::Type::Body).x,
		(unsigned int)Texthook::GetTextSize(noneText, Tokens::Type::Body).x);
	for (const std::string& each : options)
		widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(each, Tokens::Type::Body).x);
	const unsigned int bar = options.size() > rows ? Scrollbar::GutterWidth() : 0;
	const unsigned int around = 2 * SUBMENU_TEXT_LEFT + bar;
	width = (std::min)((std::max)(widest + around, (unsigned int)SUBMENU_MIN_WIDTH),
		(unsigned int)SUBMENU_MAX_WIDTH);
	labels.clear();
	for (const std::string& each : options)
		labels.push_back(Texthook::Fit(each, width - around, Tokens::Type::Body));

	const MenuPlace::Point at = MenuPlace::Beside(menu, rowTop, width, GetYSize(), SUBMENU_LAP,
		Hook::GetScreenWidth(), Hook::GetScreenHeight());
	x = at.x;
	y = at.y;
	open = true;

	search->SetXSize(width - 2 * SUBMENU_PADDING);
	search->SetPlaceholder(searchHint);
	search->Clear();
	search->SetFocused(true);
	Find();
}

void Submenu::Close() {
	if (!open)
		return;
	search->SetFocused(false);
	search->Clear();
	open = false;
	pressed = -1;
	pressedSearch = dragging = false;
}

// With something typed the first option it leaves is the one Enter picks.
void Submenu::Find() {
	needle = ListTree::Needle(search->GetText());
	found.clear();
	for (unsigned int i = 0; i < options.size(); i++)
		if (ListTree::Finds(options[i], needle))
			found.push_back(i);
	first = 0;
	keyed = needle.empty() || found.empty() ? -1 : 0;
}

unsigned int Submenu::ListTop() const {
	return y + SUBMENU_PADDING + search->GetYSize() + SUBMENU_PADDING;
}

unsigned int Submenu::ListHeight() const {
	return rows * MENU_ROW_HEIGHT;
}

unsigned int Submenu::GetYSize() {
	return SUBMENU_PADDING + search->GetYSize() + SUBMENU_PADDING + ListHeight() + MENU_PADDING;
}

unsigned int Submenu::MaxFirst() const {
	return found.size() > rows ? (unsigned int)found.size() - rows : 0;
}

unsigned int Submenu::BarLeft() const {
	return x + width - MENU_PADDING - Scrollbar::Width();
}

unsigned int Submenu::ThumbHeight() const {
	return Scrollbar::ThumbHeight(ListHeight(), rows, (unsigned int)found.size(), SUBMENU_THUMB_MIN);
}

unsigned int Submenu::ThumbTop() const {
	return Scrollbar::ThumbTop(ListTop(), ListHeight(), ThumbHeight(), first, MaxFirst());
}

bool Submenu::InBar(unsigned int atX, unsigned int atY) const {
	return Scrolls() && Scrollbar::InBar(atX, atY, BarLeft(), ListTop(), ListHeight());
}

bool Submenu::Contains(unsigned int atX, unsigned int atY) {
	return open && atX >= x && atY >= y && atX < x + width && atY < y + GetYSize();
}

int Submenu::PlaceAt(unsigned int atX, unsigned int atY) const {
	if (atX < x || atX >= x + width || atY < ListTop() || InBar(atX, atY))
		return -1;
	const unsigned int row = (atY - ListTop()) / MENU_ROW_HEIGHT;
	return row < rows && first + row < found.size() ? (int)(first + row) : -1;
}

void Submenu::ScrollTo(int place) {
	first = (unsigned int)(std::min)((std::max)(place, 0), (int)MaxFirst());
}

void Submenu::StepKeyed(int step) {
	const int count = (int)found.size();
	if (count == 0)
		return;
	keyed = keyed < 0 ? (step > 0 ? 0 : count - 1) : (keyed + step + count) % count;
	if (keyed < (int)first)
		ScrollTo(keyed);
	else if (keyed >= (int)(first + rows))
		ScrollTo(keyed - (int)rows + 1);
}

int Submenu::LeftClick(bool up, unsigned int atX, unsigned int atY) {
	if (!up) {
		pressed = PlaceAt(atX, atY);
		pressedSearch = search->InRange(atX, atY);
		if (pressedSearch) {
			search->OnLeftClick(false, atX, atY);
		} else if (InBar(atX, atY)) {
			// The thumb is taken where it was pressed; the rail either side of
			// it moves the list a page that way.
			const unsigned int thumb = ThumbTop();
			if (atY >= thumb && atY < thumb + ThumbHeight()) {
				dragging = true;
				grabOffset = (int)(atY - thumb);
			} else {
				ScrollTo((int)first + (atY < thumb ? -(int)rows : (int)rows));
			}
		}
		return -1;
	}
	if (pressedSearch)
		search->OnLeftClick(true, atX, atY);
	const int place = PlaceAt(atX, atY);
	const bool acted = place >= 0 && place == pressed && place < (int)found.size();
	pressed = -1;
	pressedSearch = dragging = false;
	return acted ? (int)found[place] : -1;
}

int Submenu::Key(bool up, BYTE key, LPARAM lParam) {
	switch (key) {
		case VK_UP:
		case VK_DOWN:
			if (!up)
				StepKeyed(key == VK_DOWN ? 1 : -1);
			return -1;
		case VK_RETURN:
			return up && keyed >= 0 && keyed < (int)found.size() ? (int)found[keyed] : -1;
	}
	search->OnKey(up, key, lParam);
	if (ListTree::Needle(search->GetText()) != needle)
		Find();
	return -1;
}

void Submenu::Wheel(int notches) {
	ScrollTo((int)first - notches);
}

void Submenu::Draw() {
	const unsigned int mouseX = (unsigned int)Hook::GetMouseX(), mouseY = (unsigned int)Hook::GetMouseY();
	if (dragging) {
		const unsigned int travel = ListHeight() > ThumbHeight() ? ListHeight() - ThumbHeight() : 0;
		first = Scrollbar::ScrollForThumbTop((int)mouseY - grabOffset - (int)ListTop(), travel, MaxFirst());
	}

	Framehook::Draw(x, y, width, GetYSize(), Tokens::Fill::Raised, BTNormal);
	search->OnDraw();

	if (found.empty())
		Texthook::Draw(x + SUBMENU_TEXT_LEFT, ListTop() + TextInset(Tokens::Type::Body, MENU_ROW_HEIGHT), None,
			Tokens::Type::Body, Tokens::Text::Muted, "%s", noneText.c_str());

	// The row under the mouse is the one lit, and the row the arrows are on while
	// the mouse is on none.
	const int mouse = dragging ? -1 : PlaceAt(mouseX, mouseY);
	const int over = mouse >= 0 ? mouse : keyed;
	const unsigned int right = Scrolls() ? x + width - MENU_PADDING - Scrollbar::GutterWidth() : x + width - 1;
	for (unsigned int row = 0; row < rows && first + row < found.size(); row++) {
		const int place = (int)(first + row);
		const unsigned int rowY = ListTop() + row * MENU_ROW_HEIGHT;
		if (place == over)
			Boxhook::Draw(x + 1, rowY, right - x - 1, MENU_ROW_HEIGHT,
				place == pressed ? Tokens::Fill::Band : Tokens::Fill::Hover, BTNormal);
		Texthook::Draw(x + SUBMENU_TEXT_LEFT, rowY + TextInset(Tokens::Type::Body, MENU_ROW_HEIGHT), None,
			Tokens::Type::Body, place == over ? Tokens::Text::Body : Tokens::Text::Value, "%s",
			labels[found[place]].c_str());
	}
	if (Scrolls())
		Scrollbar::Draw(BarLeft(), ListTop(), ListHeight(), ThumbTop(), ThumbHeight(),
			dragging || InBar(mouseX, mouseY));
}
