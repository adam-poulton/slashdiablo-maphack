#include "Combohook.h"
#include <algorithm>
#include "../../Basic/Boxhook/Boxhook.h"
#include "../../Basic/Framehook/Framehook.h"
#include "../../Basic/Scrollbar/Scrollbar.h"
#include "../../Basic/Texthook/Texthook.h"
#include "../../../D2Ptrs.h"

using namespace Drawing;
using namespace std;

// The shortest the list's thumb is drawn, so there is always something to take
// hold of.
#define COMBO_THUMB_MIN			8

void Combohook::Init(unsigned int width, unsigned int* index, std::vector<std::string> opts) {
	SetXSize(width);
	currentIndex = index;
	options = opts;
	SetFont(Tokens::Type::Body);
	arrow = true;
	maxVisible = 0;
	scroll = 0;
	dragging = false;
	dragOffset = 0;
	SetOpen(false);
}

void Combohook::SetOpen(bool open) {
	Lock();
	active = open;
	dragging = false;
	if (open) {
		Overlays::Open(this);
		// Opened with the option in force in view, moving the list no further
		// than it takes.
		unsigned int chosen = GetSelectedIndex();
		if (chosen < scroll)
			ScrollTo((int)chosen);
		else if (chosen >= scroll + VisibleRows())
			ScrollTo((int)chosen - (int)VisibleRows() + 1);
		else
			ScrollTo((int)scroll);
	} else {
		Overlays::Close(this);
	}
	Unlock();
}

Combohook::Combohook(HookVisibility visibility, unsigned int x, unsigned int y, unsigned int xSize, unsigned int* index, std::vector<std::string> opts)
	: Hook(visibility, x, y) {
	Init(xSize, index, opts);
}

Combohook::Combohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int xSize, unsigned int* index, std::vector<std::string> opts)
	: Hook(group, x, y) {
	Init(xSize, index, opts);
}

// Where the value and the options are drawn from, which is the one place the
// two ways of laying a box out are told apart: a box with an arrow keeps its
// value clear of the left frame, and one without puts it in the middle of the
// room the missing arrow leaves.
unsigned int Combohook::ValueX(unsigned int x, unsigned int width) {
	return arrow ? (x + COMBO_PADDING_X) : (x + (width / 2));
}

int Combohook::ValueAlignment() {
	return arrow ? None : Center;
}

unsigned int Combohook::VisibleRows() {
	unsigned int count = (unsigned int)options.size();
	return (maxVisible == 0 || count < maxVisible) ? count : maxVisible;
}

unsigned int Combohook::MaxScroll() {
	return (unsigned int)options.size() - VisibleRows();
}

void Combohook::ScrollTo(int first) {
	int most = (int)MaxScroll();
	scroll = (unsigned int)(first < 0 ? 0 : (first > most ? most : first));
}

unsigned int Combohook::GetListY() {
	unsigned int below = GetY() + GetYSize();
	unsigned int height = GetListHeight();
	if (below + height > Hook::GetScreenHeight() && GetY() >= height)
		return GetY() - height;
	return below;
}

unsigned int Combohook::BarLeft() {
	return GetX() + GetXSize() - COMBO_SCROLLBAR_INSET - Scrollbar::Width();
}

unsigned int Combohook::ThumbHeight() {
	return Scrollbar::ThumbHeight(GetListHeight(), VisibleRows(),
		(unsigned int)options.size(), COMBO_THUMB_MIN);
}

unsigned int Combohook::ThumbTop() {
	return Scrollbar::ThumbTop(GetListY(), GetListHeight(), ThumbHeight(), scroll,
		MaxScroll());
}

bool Combohook::InBar(unsigned int x, unsigned int y) {
	return Scrolls() && Scrollbar::InBar(x, y, BarLeft(), GetListY(), GetListHeight());
}

int Combohook::OptionAt(unsigned int x, unsigned int y) {
	unsigned int top = GetListY();
	if (x < GetX() || x >= GetX() + GetXSize() || y < top || y >= top + GetListHeight())
		return -1;
	if (InBar(x, y))
		return -1;
	unsigned int index = scroll + (y - top) / GetRowHeight();
	return index < options.size() ? (int)index : -1;
}

bool Combohook::OverlayContains(unsigned int x, unsigned int y) {
	const unsigned int top = GetListY();
	return active && x >= GetX() && x < GetX() + GetXSize() && y >= top &&
		y < top + GetListHeight();
}

bool Combohook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!active) {
		if (!InHook(x, y))
			return false;
		if (up)
			SetOpen(true);
		return true;
	}

	if (dragging) {
		if (up)
			dragging = false;
		return true;
	}
	if (InBar(x, y)) {
		// The thumb is taken where it was pressed; the rail either side of it
		// moves the list a page that way.
		if (!up) {
			unsigned int thumbTop = ThumbTop();
			if (y >= thumbTop && y < thumbTop + ThumbHeight()) {
				dragging = true;
				dragOffset = (int)(y - thumbTop);
			} else {
				int page = (int)VisibleRows();
				ScrollTo((int)scroll + (y < thumbTop ? -page : page));
			}
		}
		return true;
	}
	int option = OptionAt(x, y);
	if (option >= 0) {
		if (up) {
			SetSelectedIndex((unsigned int)option);
			SetOpen(false);
			OnSelected((unsigned int)option);
		}
		return true;
	}
	// The box itself shuts the list it opened.
	if (InHook(x, y)) {
		if (up)
			SetOpen(false);
		return true;
	}
	SetOpen(false);
	return false;
}

// A notch a row, rather than the rows a long list moves by: the list is short,
// and a page of it at a time would skip past most of what it holds.
bool Combohook::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!active || !Scrolls())
		return false;
	unsigned int top = GetListY();
	if (x < GetX() || x >= GetX() + GetXSize() || y < top || y >= top + GetListHeight())
		return false;
	ScrollTo((int)scroll - notches);
	return true;
}

void Combohook::DrawOption(unsigned int index, unsigned int x, unsigned int y,
		unsigned int width, TextColor color) {
	Texthook::Draw(ValueX(x, width), y + COMBO_PADDING_TOP, ValueAlignment(), GetFont(),
		color, "%s",
		options.at(index).c_str());
}

void Combohook::OnDraw() {
	// Every other hook checks this for itself, and a box that ignored it was
	// drawn wherever it had last been laid out however switched off it was.
	if (!IsActive() || options.empty())
		return;

	TextColor valueColor = IsEnabled() ? Tokens::Text::Action : Tokens::Text::Disabled;
	Framehook::Draw(GetX(), GetY(), GetXSize(), GetYSize(), Tokens::Fill::Base, BTNormal);
	DrawOption(GetSelectedIndex(), GetX(), GetY(), GetXSize(), valueColor);
	if (arrow) {
		// As far in from the right of the frame as the value is from the left.
		Texthook::Draw(GetX() + GetXSize() - COMBO_PADDING_X, GetY() + GetTextInset(), Right, GetFont(),
			IsEnabled() ? (IsHovered() || active ?
				Tokens::Text::ActionHover : Tokens::Text::Action)
				: Tokens::Text::Disabled, "v");
	}
	// The open list is not drawn here; see DrawOpenList().
}

void Combohook::DrawOpenList() {
	if (!active)
		return;

	unsigned int mouseX = Hook::GetMouseX();
	unsigned int mouseY = Hook::GetMouseY();
	unsigned int top = GetListY();
	unsigned int height = GetListHeight();
	if (dragging) {
		unsigned int travel = height > ThumbHeight() ? height - ThumbHeight() : 0;
		scroll = Scrollbar::ScrollForThumbTop((int)mouseY - dragOffset - (int)top, travel,
			MaxScroll());
	}

	Framehook::Draw(GetX(), top, GetXSize(), height, Tokens::Fill::Base, BTNormal);
	int hovered = dragging ? -1 : OptionAt(mouseX, mouseY);
	unsigned int rows = VisibleRows();
	for (unsigned int n = scroll; n < scroll + rows && n < options.size(); n++) {
		// An option is drawn at the same inset as the value in the closed box, so
		// the one the box is showing does not shift as the list opens over it.
		//
		// A band behind the option under the mouse, and the one the box is
		// showing in white, so what a click would pick and what is picked now
		// can both be found without reading down the list.
		if (hovered == (int)n) {
			unsigned int bandRight = Scrolls() ? BarLeft() : GetX() + GetXSize();
			Boxhook::Draw(GetX() + 1, GetOptionY(n), bandRight - GetX() - 1,
				GetRowHeight(), Tokens::Fill::Band, BTNormal);
		}
		TextColor color = (n == GetSelectedIndex()) ? Tokens::Text::Selected :
			(hovered == (int)n ? Tokens::Text::ActionHover : Tokens::Text::Action);
		DrawOption(n, GetX(), GetOptionY(n), GetXSize(), color);
	}
	if (Scrolls()) {
		bool lit = dragging || InBar(mouseX, mouseY);
		Scrollbar::Draw(BarLeft(), top, height, ThumbTop(), ThumbHeight(), lit);
	}
}

bool Combohook::OnFocusKey(bool up, BYTE key) {
	if (key != VK_UP && key != VK_DOWN)
		return Hook::OnFocusKey(up, key);
	if (up || options.empty())
		return true;
	const int chosen = (int)GetSelectedIndex() + (key == VK_UP ? -1 : 1);
	if (chosen < 0 || chosen >= (int)options.size())
		return true;
	SetSelectedIndex((unsigned int)chosen);
	if ((unsigned int)chosen < scroll)
		ScrollTo(chosen);
	else if ((unsigned int)chosen >= scroll + VisibleRows())
		ScrollTo(chosen - (int)VisibleRows() + 1);
	OnSelected((unsigned int)chosen);
	return true;
}

unsigned int Combohook::GetNaturalXSize() {
	unsigned int widest = 0;
	for (const std::string& option : options)
		widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(option, GetFont()).x);
	unsigned int width = widest + 2 * COMBO_PADDING_X;
	if (arrow)
		width += COMBO_ARROW_ROOM + (unsigned int)Texthook::GetTextSize("v", GetFont()).x;
	return width;
}
