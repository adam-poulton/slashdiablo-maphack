#include "Completionhook.h"
#include <algorithm>
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Scrollbar/Scrollbar.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
#include "../../Molecules/Combohook/Combohook.h"
#include "../../Molecules/Inputhook/Inputhook.h"
#include "../../Molecules/Tooltiphook/Tooltiphook.h"

using namespace Drawing;

// How many rows show before the list scrolls.
#define COMPLETION_ROWS			8

// How wide a row's label is drawn: as much as the list has room for inside its
// box, and never wider than the most. A box with room for less than the least
// is too narrow to keep the list inside, and the list reaches past it with its
// labels as wide as the most. A label cut short is said in full in the tooltip.
#define COMPLETION_LABEL_MAX	200
#define COMPLETION_LABEL_MIN	80

// Between a row's label and what is said beside it.
#define COMPLETION_DETAIL_GAP	Tokens::Space::L

// The square a colour is shown in, and the gap between it and its word.
#define COMPLETION_SWATCH		7
#define COMPLETION_SWATCH_GAP	Tokens::Space::XS

// The tooltip beside the list, as wide as the Forge's own.
#define COMPLETION_TIP_WIDTH	240
#define COMPLETION_TIP_COLOR	Tokens::Text::Muted

// Kept clear of the screen's edge.
#define COMPLETION_SCREEN_EDGE	Tokens::Space::XS

// The shortest the thumb is drawn, as a dropdown's is.
#define COMPLETION_THUMB_MIN	8

Completionhook::Completionhook(Inputhook* box, Source source) :
		Hook(box->GetGroup(), 0, 0), box(box), source(source), tip(NULL), open(false),
		picked(0), scroll(0), seenCaret(0), listX(0), listY(0), listWidth(0), labelWidth(0),
		detailWidth(0), barRoom(0), pressedRow(-1), dragging(false), dragOffset(0), tipFor(-1),
		wantOpen(false) {
	seenText = box->GetText();
	seenCaret = box->GetCursorPosition();
	tip = new Tooltiphook(box->GetScreen(), 0, 0);
	tip->SetActive(false);
}

Completionhook::~Completionhook() {
	Overlays::Close(this);
	delete tip;
}

void Completionhook::SetOpen(bool now) {
	Lock();
	open = now;
	dragging = false;
	pressedRow = -1;
	tipFor = -1;
	if (now) {
		Overlays::Open(this);
	} else {
		Overlays::Close(this);
		// Measured afresh as it next opens. While it is open it only grows, so
		// it does not jump about as the list narrows.
		listWidth = 0;
		barRoom = 0;
	}
	Unlock();
}

unsigned int Completionhook::VisibleRows() {
	unsigned int count = (unsigned int)shown.offered.size();
	return count < COMPLETION_ROWS ? count : COMPLETION_ROWS;
}

unsigned int Completionhook::MaxScroll() {
	return (unsigned int)shown.offered.size() - VisibleRows();
}

// As tall as a dropdown's rows, so the two lists look alike.
unsigned int Completionhook::RowHeight() {
	return BaselineOffset(Tokens::Type::Body) + COMBO_PADDING_Y;
}

unsigned int Completionhook::ListHeight() {
	return VisibleRows() * RowHeight();
}

bool Completionhook::Scrolls() {
	return VisibleRows() < shown.offered.size();
}

unsigned int Completionhook::BarLeft() {
	return listX + listWidth - COMBO_SCROLLBAR_INSET - Scrollbar::Width();
}

unsigned int Completionhook::ThumbHeight() {
	return Scrollbar::ThumbHeight(ListHeight(), VisibleRows(),
		(unsigned int)shown.offered.size(), COMPLETION_THUMB_MIN);
}

unsigned int Completionhook::ThumbTop() {
	return Scrollbar::ThumbTop(listY, ListHeight(), ThumbHeight(), scroll, MaxScroll());
}

bool Completionhook::InBar(unsigned int x, unsigned int y) {
	return Scrolls() && Scrollbar::InBar(x, y, BarLeft(), listY, ListHeight());
}

int Completionhook::RowAt(unsigned int x, unsigned int y) {
	if (!OverlayContains(x, y) || InBar(x, y))
		return -1;
	unsigned int index = scroll + (y - listY) / RowHeight();
	return index < shown.offered.size() ? (int)index : -1;
}

bool Completionhook::OverlayContains(unsigned int x, unsigned int y) {
	return open && x >= listX && x < listX + listWidth && y >= listY &&
		y < listY + ListHeight();
}

// Moves the pick, round from either end to the other, and the list no further
// than it takes to keep the pick in view.
void Completionhook::Pick(int index) {
	int count = (int)shown.offered.size();
	if (count == 0)
		return;
	picked = (unsigned int)(((index % count) + count) % count);
	if (picked < scroll)
		scroll = picked;
	else if (picked >= scroll + VisibleRows())
		scroll = picked - VisibleRows() + 1;
}

void Completionhook::Read() {
	const bool typing = box->IsActive() && box->IsEnabled() && box->IsFocused() &&
		!box->IsSelected();
	const std::string text = box->GetText();
	const unsigned int caret = box->GetCursorPosition();
	const bool edited = text != seenText;
	const bool moved = caret != seenCaret;
	const bool asked = wantOpen;
	seenText = text;
	seenCaret = caret;
	wantOpen = false;
	if (!typing) {
		if (open)
			SetOpen(false);
		return;
	}
	if (!edited && !asked && !(open && moved))
		return;

	Completions next = source(text, caret);
	if (next.offered.empty()) {
		if (open)
			SetOpen(false);
		return;
	}
	shown = next;
	picked = 0;
	scroll = 0;
	tipFor = -1;
	Measure();
	if (!open)
		SetOpen(true);
}

void Completionhook::Measure() {
	detailWidth = 0;
	for (const Completion& each : shown.offered) {
		unsigned int detail = (unsigned int)Texthook::GetTextSize(each.detail, Tokens::Type::Body).x;
		if (each.swatch >= 0)
			detail += COMPLETION_SWATCH + COMPLETION_SWATCH_GAP;
		detailWidth = (std::max)(detailWidth, detail);
	}
	if (Scrolls())
		barRoom = COMBO_SCROLLBAR_INSET + Scrollbar::Width();
	unsigned int around = 2 * Tokens::Size::PadBox + barRoom;
	if (detailWidth > 0)
		around += COMPLETION_DETAIL_GAP + detailWidth;

	const unsigned int room = box->GetXSize() > around ? box->GetXSize() - around : 0;
	const unsigned int most = room < COMPLETION_LABEL_MIN ? COMPLETION_LABEL_MAX :
		(std::min)(room, (unsigned int)COMPLETION_LABEL_MAX);
	labelWidth = 0;
	fitted.clear();
	for (const Completion& each : shown.offered) {
		unsigned int width = (unsigned int)Texthook::GetTextSize(each.label, Tokens::Type::Body).x;
		fitted.push_back(width > most ? Texthook::Fit(each.label, most, Tokens::Type::Body) : each.label);
		labelWidth = (std::max)(labelWidth, (std::min)(width, most));
	}
	listWidth = (std::max)(listWidth, around + labelWidth);
}

// Under the box, with each row's label starting where what is being typed
// starts, moved back toward the box's left edge as far as it takes to end
// where the box does, and over the box where the screen has no room under it.
void Completionhook::Place() {
	const unsigned int screenWidth = Hook::GetScreenWidth();
	const unsigned int screenHeight = Hook::GetScreenHeight();
	const unsigned int boxLeft = box->GetX();
	const unsigned int boxRight = boxLeft + box->GetXSize();
	unsigned int at = box->XOfPosition(shown.from);
	listX = at > (unsigned int)Tokens::Size::PadBox ? at - Tokens::Size::PadBox : 0;
	if (listX + listWidth > boxRight)
		listX = boxRight > listWidth ? boxRight - listWidth : 0;
	if (listX < boxLeft)
		listX = boxLeft;
	if (listX + listWidth + COMPLETION_SCREEN_EDGE > screenWidth)
		listX = screenWidth > listWidth + COMPLETION_SCREEN_EDGE ?
			screenWidth - listWidth - COMPLETION_SCREEN_EDGE : 0;
	const unsigned int height = ListHeight();
	listY = box->GetY() + box->GetYSize();
	if (listY + height > screenHeight && box->GetY() >= height)
		listY = box->GetY() - height;
}

void Completionhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	Read();
	Unlock();
}

void Completionhook::DrawOverlay() {
	Lock();
	if (!open || shown.offered.empty()) {
		Unlock();
		return;
	}
	Place();

	const unsigned int mouseX = Hook::GetMouseX();
	const unsigned int mouseY = Hook::GetMouseY();
	const unsigned int height = ListHeight();
	const unsigned int rowHeight = RowHeight();
	if (dragging) {
		unsigned int travel = height > ThumbHeight() ? height - ThumbHeight() : 0;
		scroll = Scrollbar::ScrollForThumbTop((int)mouseY - dragOffset - (int)listY, travel,
			MaxScroll());
	}

	Framehook::Draw(listX, listY, listWidth, height, Tokens::Fill::Raised, BTNormal);
	const int hovered = dragging ? -1 : RowAt(mouseX, mouseY);
	const unsigned int textInset = TextInset(Tokens::Type::Body, rowHeight);
	const unsigned int bandRight = Scrolls() ? BarLeft() : listX + listWidth - 1;
	const unsigned int detailRight = listX + listWidth - Tokens::Size::PadBox - barRoom;
	for (unsigned int n = scroll; n < scroll + VisibleRows(); n++) {
		const Completion& each = shown.offered[n];
		const unsigned int y = listY + (n - scroll) * rowHeight;
		// A band behind the one Enter would finish with, and a fainter one
		// behind the one under the mouse, as a dropdown's list has.
		if (hovered == (int)n || n == picked)
			Boxhook::Draw(listX + 1, y, bandRight - listX - 1, rowHeight,
				hovered == (int)n ? Tokens::Fill::Hover : Tokens::Fill::Band, BTNormal);
		TextColor color = n == picked ? Tokens::Text::Selected :
			(hovered == (int)n ? Tokens::Text::Body : Tokens::Text::Value);
		Texthook::Draw(listX + Tokens::Size::PadBox, y + textInset, None, Tokens::Type::Body,
			color, "%s", fitted[n].c_str());

		unsigned int detailLeft = detailRight -
			(unsigned int)Texthook::GetTextSize(each.detail, Tokens::Type::Body).x;
		Texthook::Draw(detailLeft, y + textInset, None, Tokens::Type::Body,
			Tokens::Text::Muted, "%s", each.detail.c_str());
		if (each.swatch >= 0) {
			unsigned int swatchX = detailLeft - COMPLETION_SWATCH_GAP - COMPLETION_SWATCH;
			unsigned int swatchY = y + (rowHeight - COMPLETION_SWATCH) / 2;
			Boxhook::Draw(swatchX, swatchY, COMPLETION_SWATCH, COMPLETION_SWATCH,
				(unsigned int)each.swatch, BTNormal);
			// Edged, so a black one shows against the list.
			Framehook::DrawEdge(swatchX, swatchY, COMPLETION_SWATCH, COMPLETION_SWATCH,
				Tokens::Fill::Edge);
		}
	}
	if (Scrolls()) {
		bool lit = dragging || InBar(mouseX, mouseY);
		Scrollbar::Draw(BarLeft(), listY, height, ThumbTop(), ThumbHeight(), lit);
	}

	const int described = hovered >= 0 ? hovered : (int)picked;
	const bool cut = described < (int)fitted.size() &&
		fitted[described] != shown.offered[described].label;
	if (described < (int)shown.offered.size() && (cut || !shown.offered[described].help.empty())) {
		if (described != tipFor) {
			std::vector<TooltipLine> lines;
			if (cut)
				lines.push_back(TooltipLine(shown.offered[described].label, Tokens::Text::Body));
			if (!shown.offered[described].help.empty())
				lines.push_back(TooltipLine(shown.offered[described].help, COMPLETION_TIP_COLOR));
			tip->SetMaxWidth(COMPLETION_TIP_WIDTH);
			tip->SetLines(lines);
			tipFor = described;
		}
		// After SetLines(): where it fits depends on how big it turned out.
		tip->PlaceBeside(listX, listY, listWidth, height);
		tip->Paint();
	}
	Unlock();
}

// Asked of the source again, on the text as it is now: it may have been typed
// in since the list was last drawn. The one to finish with is told by its id and
// what it puts in, since two can be listed under one label, as two stats can read
// alike.
void Completionhook::Finish(unsigned int index) {
	Lock();
	if (index >= shown.offered.size()) {
		Unlock();
		return;
	}
	const Completion wanted = shown.offered[index];
	Completions now = source(box->GetText(), box->GetCursorPosition());
	bool more = false;
	for (const Completion& each : now.offered) {
		if (each.insert != wanted.insert || each.id != wanted.id)
			continue;
		box->Splice(now.from, now.length, each.insert, now.from + each.caret);
		more = each.more;
		if (onPicked) {
			const std::function<void(int)> handler = onPicked;
			const int id = each.id;
			Post([handler, id]() { handler(id); });
		}
		break;
	}
	seenText = box->GetText();
	seenCaret = box->GetCursorPosition();
	SetOpen(false);
	wantOpen = more;
	Unlock();
}

bool Completionhook::OnKey(bool up, BYTE key, LPARAM lParam) {
	const bool ctrl = (GetKeyState(VK_LCONTROL) & 0x80) || (GetKeyState(VK_RCONTROL) & 0x80);
	if (!open) {
		// Ctrl and the space bar ask for the list where typing has not opened
		// it, as after Escape.
		if (ctrl && key == VK_SPACE && box->IsFocused()) {
			if (!up)
				wantOpen = true;
			return true;
		}
		return false;
	}
	switch (key) {
		case VK_UP:
		case VK_DOWN:
			if (!up) {
				Lock();
				Pick((int)picked + (key == VK_UP ? -1 : 1));
				Unlock();
			}
			return true;
		case VK_PRIOR:
		case VK_NEXT:
			if (!up) {
				Lock();
				// A page, stopping at either end rather than going round.
				int page = (int)VisibleRows() - 1;
				int to = (int)picked + (key == VK_PRIOR ? -page : page);
				int last = (int)shown.offered.size() - 1;
				Pick(to < 0 ? 0 : (to > last ? last : to));
				Unlock();
			}
			return true;
		case VK_RETURN:
		case VK_TAB:
			if (!up)
				Finish(picked);
			return true;
		case VK_SPACE:
			return ctrl;
	}
	return false;
}

bool Completionhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!open)
		return false;
	Lock();
	bool taken = true;
	if (!up) {
		if (InBar(x, y)) {
			// The thumb is taken where it was pressed; the rail either side of
			// it moves the list a page that way.
			unsigned int thumbTop = ThumbTop();
			if (y >= thumbTop && y < thumbTop + ThumbHeight()) {
				dragging = true;
				dragOffset = (int)(y - thumbTop);
			} else {
				int page = (int)VisibleRows();
				int to = (int)scroll + (y < thumbTop ? -page : page);
				int most = (int)MaxScroll();
				scroll = (unsigned int)(to < 0 ? 0 : (to > most ? most : to));
			}
		} else {
			pressedRow = RowAt(x, y);
			taken = OverlayContains(x, y);
		}
	} else if (dragging) {
		dragging = false;
	} else {
		int row = RowAt(x, y);
		int pressed = pressedRow;
		pressedRow = -1;
		if (row >= 0 && row == pressed) {
			Unlock();
			Finish((unsigned int)row);
			return true;
		}
	}
	Unlock();
	return taken;
}

// A notch a row, as a dropdown's list moves.
bool Completionhook::OnMouseWheel(int notches, unsigned int x, unsigned int y) {
	if (!open || !Scrolls() || !OverlayContains(x, y))
		return false;
	Lock();
	int to = (int)scroll - notches;
	int most = (int)MaxScroll();
	scroll = (unsigned int)(to < 0 ? 0 : (to > most ? most : to));
	Unlock();
	return true;
}
