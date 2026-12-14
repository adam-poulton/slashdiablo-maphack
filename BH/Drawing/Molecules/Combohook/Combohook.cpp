#include "Combohook.h"
#include <algorithm>
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Icons/Icons.h"
#include "../../Atoms/Scrollbar/Scrollbar.h"
#include "../../Atoms/Texthook/Texthook.h"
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
		// Opened with the option in force in view.
		Reveal(GetSelectedIndex());
	} else {
		Overlays::Close(this);
		OnShut();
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

void Combohook::Reveal(unsigned int index) {
	if (index < scroll)
		ScrollTo((int)index);
	else if (index >= scroll + VisibleRows())
		ScrollTo((int)index - (int)VisibleRows() + 1);
	else
		ScrollTo((int)scroll);
}

bool Combohook::Choose(unsigned int index) {
	SetSelectedIndex(index);
	OnSelected(index);
	return true;
}

unsigned int Combohook::WidestOption() {
	unsigned int widest = 0;
	for (const std::string& option : options)
		widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(option, GetFont()).x);
	return widest;
}

unsigned int Combohook::GetListWidth() {
	if (!arrow)
		return GetXSize();
	return (std::max)(GetXSize(), WidestOption() + OptionExtra() + 2 * COMBO_PADDING_X +
		(Scrolls() ? COMBO_SCROLLBAR_INSET + Scrollbar::Width() : 0));
}

unsigned int Combohook::GetListX() {
	const unsigned int width = GetListWidth(), screen = Hook::GetScreenWidth();
	return GetX() + width > screen && width <= screen ? screen - width : GetX();
}

unsigned int Combohook::GetListY() {
	unsigned int below = GetY() + GetYSize();
	unsigned int height = GetListHeight();
	if (below + height > Hook::GetScreenHeight() && GetY() >= height)
		return GetY() - height;
	return below;
}

unsigned int Combohook::BarLeft() {
	return GetListX() + GetListWidth() - COMBO_SCROLLBAR_INSET - Scrollbar::Width();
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
	if (!InList(x, y) || InBar(x, y))
		return -1;
	unsigned int index = scroll + (y - top) / GetRowHeight();
	return index < options.size() ? (int)index : -1;
}

bool Combohook::InList(unsigned int x, unsigned int y) {
	const unsigned int left = GetListX(), top = GetListY();
	return x >= left && x < left + GetListWidth() && y >= top && y < top + GetListHeight();
}

bool Combohook::OverlayContains(unsigned int x, unsigned int y) {
	return active && InList(x, y);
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
		if (up && Choose((unsigned int)option))
			SetOpen(false);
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
	if (!active || !Scrolls() || !InList(x, y))
		return false;
	ScrollTo((int)scroll - notches * (int)Scrollbar::WheelRows());
	return true;
}

TextColor Combohook::OptionColor(unsigned int index, TextColor state) {
	return index < optionColors.size() ? optionColors[index] : state;
}

void Combohook::DrawOption(unsigned int index, unsigned int x, unsigned int y,
		unsigned int width, unsigned int room, TextColor color) {
	Texthook::Draw(ValueX(x, width), y + GetTextInset(), ValueAlignment(), GetFont(),
		color, "%s", Texthook::Fit(options.at(index), room, GetFont()).c_str());
}

void Combohook::DrawValue(unsigned int x, unsigned int y, unsigned int width,
		unsigned int room, bool enabled) {
	const unsigned int selected = GetSelectedIndex();
	DrawOption(selected, x, y, width, room,
		enabled ? OptionColor(selected, Tokens::Text::Value) : Tokens::Text::Disabled);
}

void Combohook::OnDraw() {
	// Every other hook checks this for itself, and a box that ignored it was
	// drawn wherever it had last been laid out however switched off it was.
	if (!IsActive() || options.empty())
		return;

	// A box, as a text box is: solid, with an edge that is the accent while the
	// keyboard is on it and a step brighter under the mouse or while its list
	// is open.
	const bool enabled = IsEnabled();
	const bool lit = enabled && (IsHovered() || active);
	Boxhook::Draw(GetX(), GetY(), GetXSize(), GetYSize(), Tokens::Fill::Base, BTNormal);
	Framehook::DrawEdge(GetX(), GetY(), GetXSize(), GetYSize(),
		!enabled ? Tokens::Fill::Rule : (IsFocusMarked() ? Tokens::Fill::Accent :
		(lit ? Tokens::Fill::Mark : Tokens::Fill::Edge)));
	// Cut to the room ahead of the arrow, in a box narrower than its options.
	const int room = (int)GetXSize() -
		(arrow ? 2 * COMBO_PADDING_X + COMBO_ARROW_SIZE + Tokens::Space::XXS : 0);
	DrawValue(GetX(), GetY(), GetXSize(), (unsigned int)(std::max)(room, 0), enabled);
	if (arrow) {
		// As far in from the right of the edge as the value is from the left,
		// and in the middle of the box's height.
		Icons::Draw(Icons::ChevronDown, GetX() + GetXSize() - COMBO_PADDING_X - COMBO_ARROW_SIZE,
			GetY() + (GetYSize() - COMBO_ARROW_SIZE) / 2, COMBO_ARROW_SIZE,
			!enabled ? Tokens::Fill::Edge : (lit ? Tokens::Fill::Lit : Tokens::Fill::Mark));
	}
	// The open list is not drawn here; see DrawOpenList().
}

void Combohook::DrawOpenList() {
	if (!active)
		return;

	unsigned int mouseX = Hook::GetMouseX();
	unsigned int mouseY = Hook::GetMouseY();
	const unsigned int left = GetListX(), width = GetListWidth();
	unsigned int top = GetListY();
	unsigned int height = GetListHeight();
	if (dragging) {
		unsigned int travel = height > ThumbHeight() ? height - ThumbHeight() : 0;
		scroll = Scrollbar::ScrollForThumbTop((int)mouseY - dragOffset - (int)top, travel,
			MaxScroll());
	}

	Framehook::Draw(left, top, width, height, Tokens::Fill::Raised, BTNormal);
	int hovered = dragging ? -1 : OptionAt(mouseX, mouseY);
	unsigned int rows = VisibleRows();
	for (unsigned int n = scroll; n < scroll + rows && n < options.size(); n++) {
		// An option is drawn at the same inset as the value in the closed box, so
		// the one the box is showing does not shift as the list opens over it.
		//
		// A band behind the option the box is showing, in white, and a fainter
		// one behind the option under the mouse, so what is picked now and what
		// a click would pick can both be found without reading down the list.
		const bool chosen = IsMarked(n);
		if (hovered == (int)n || chosen) {
			unsigned int bandRight = Scrolls() ? BarLeft() : left + width - 1;
			Boxhook::Draw(left + 1, GetOptionY(n), bandRight - left - 1, GetRowHeight(),
				hovered == (int)n ? Tokens::Fill::Hover : Tokens::Fill::Band, BTNormal);
		}
		TextColor color = chosen ? Tokens::Text::Selected :
			(hovered == (int)n ? Tokens::Text::Body : Tokens::Text::Value);
		DrawOption(n, left, GetOptionY(n), width, width, OptionColor(n, color));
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
	Reveal((unsigned int)chosen);
	OnSelected((unsigned int)chosen);
	return true;
}

unsigned int Combohook::GetNaturalXSize() {
	unsigned int width = WidestOption() + OptionExtra() + 2 * COMBO_PADDING_X;
	if (arrow)
		width += COMBO_ARROW_ROOM + COMBO_ARROW_SIZE;
	return width;
}
