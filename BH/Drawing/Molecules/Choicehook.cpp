#include "Choicehook.h"
#include <algorithm>
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Atoms/Framehook/Framehook.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Texthook/TextMetrics.h"

using namespace Drawing;

#define CHOICE_FONT			Tokens::Type::Body

// The mark ahead of a segment's word, and the space between the two.
#define SEGMENT_MARK_SIZE	8
#define SEGMENT_LABEL_GAP	Tokens::Space::XS

#define RADIO_ROW_HEIGHT	16

// The dot in the mark of the option chosen, which is one size in any mark.
#define CHOICE_DOT_SIZE		4

Choicehook::Choicehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
		const std::vector<std::string>& options) :
	Hook(group, x, y), options(options), value(value), pressed(-1) {}

// Clamped to the options there are: the value belongs to whoever made the
// control, and can name one that does not exist.
unsigned int Choicehook::GetChosen() {
	if (!value || options.empty())
		return 0;
	return *value < options.size() ? *value : (unsigned int)options.size() - 1;
}

void Choicehook::SetChosen(unsigned int option) {
	if (!value || option >= options.size())
		return;
	Lock();
	*value = option;
	Unlock();
}

// A square with its corners taken off, which at this size reads as round.
void Choicehook::DrawMark(unsigned int x, unsigned int y, unsigned int side, bool chosen, bool hovered) {
	const bool enabled = IsEnabled();
	const int edge = !enabled ? Tokens::Fill::Rule :
		(chosen ? Tokens::Fill::Accent : (hovered ? Tokens::Fill::Mark : Tokens::Fill::Edge));
	Boxhook::Draw(x + 2, y, side - 4, 1, edge, BTNormal);
	Boxhook::Draw(x + 2, y + side - 1, side - 4, 1, edge, BTNormal);
	Boxhook::Draw(x, y + 2, 1, side - 4, edge, BTNormal);
	Boxhook::Draw(x + side - 1, y + 2, 1, side - 4, edge, BTNormal);
	Boxhook::Draw(x + 1, y + 1, 1, 1, edge, BTNormal);
	Boxhook::Draw(x + side - 2, y + 1, 1, 1, edge, BTNormal);
	Boxhook::Draw(x + 1, y + side - 2, 1, 1, edge, BTNormal);
	Boxhook::Draw(x + side - 2, y + side - 2, 1, 1, edge, BTNormal);
	if (chosen) {
		const unsigned int inset = (side - CHOICE_DOT_SIZE) / 2;
		Boxhook::Draw(x + inset, y + inset, CHOICE_DOT_SIZE, CHOICE_DOT_SIZE,
			enabled ? Tokens::Fill::Accent : Tokens::Fill::Mark, BTNormal);
	}
}

int Choicehook::Hovered() {
	if (!IsHovered())
		return -1;
	return OptionAt((unsigned int)Hook::GetMouseX(), (unsigned int)Hook::GetMouseY());
}

bool Choicehook::OnFocusKey(bool up, BYTE key) {
	if (key != PreviousKey() && key != NextKey())
		return false;
	if (!up) {
		const int chosen = (int)GetChosen() + (key == PreviousKey() ? -1 : 1);
		if (chosen >= 0 && chosen < (int)options.size()) {
			SetChosen((unsigned int)chosen);
			Clicked();
		}
	}
	return true;
}

// Claimed on the press so the release is paired back here, and chosen at the
// release, on the option the press was on.
bool Choicehook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	const int option = OptionAt(x, y);
	if (!up) {
		pressed = option;
		return true;
	}
	if (option >= 0 && option == pressed) {
		SetChosen((unsigned int)option);
		Clicked();
	}
	pressed = -1;
	return true;
}

Segmentedhook::Segmentedhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
		const std::vector<std::string>& options) :
	Choicehook(group, x, y, value, options), width(0), fill(false) {}

std::vector<unsigned int> Segmentedhook::Contents() {
	std::vector<unsigned int> contents;
	for (const std::string& option : options)
		contents.push_back(SEGMENT_MARK_SIZE + SEGMENT_LABEL_GAP +
			(unsigned int)Texthook::GetTextSize(option, CHOICE_FONT).x);
	return contents;
}

std::vector<TabSpan> Segmentedhook::Spans() {
	return LayTabs(Contents(), std::vector<bool>(), Tokens::Size::PadBox, fill ? width : 0);
}

unsigned int Segmentedhook::GetXSize() {
	return fill && width > 0 ? width : GetNaturalXSize();
}

unsigned int Segmentedhook::GetNaturalXSize() {
	const std::vector<TabSpan> spans = LayTabs(Contents(), std::vector<bool>(), Tokens::Size::PadBox, 0);
	return spans.empty() ? 0 : spans.back().x + spans.back().width;
}

unsigned int Segmentedhook::GetTextInset() {
	return (Tokens::Size::Control - BodyTextHeight) / 2;
}

int Segmentedhook::OptionAt(unsigned int x, unsigned int y) {
	if (x < GetX() || y < GetY() || y >= GetY() + GetYSize())
		return -1;
	return TabAt(Spans(), x - GetX());
}

void Segmentedhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const unsigned int x = GetX(), y = GetY(), height = GetYSize();
	const std::vector<unsigned int> contents = Contents();
	const std::vector<TabSpan> spans = Spans();
	const unsigned int across = spans.empty() ? 0 : spans.back().x + spans.back().width;
	const bool enabled = IsEnabled();
	const int hovered = Hovered();
	const unsigned int chosen = GetChosen();

	Boxhook::Draw(x, y, across, height, Tokens::Fill::Base, BTNormal);
	for (size_t i = 0; i < spans.size(); i++) {
		const unsigned int left = x + spans[i].x, span = spans[i].width;
		TextColor tone = Tokens::Text::Action;
		if (i == chosen) {
			// The dimmed label could not be read on the band.
			Boxhook::Draw(left, y, span, height, enabled ? Tokens::Fill::Band : Tokens::Fill::Raised,
				BTNormal);
			tone = Tokens::Text::Selected;
		} else if ((int)i == hovered) {
			Boxhook::Draw(left, y, span, height, Tokens::Fill::Hover, BTNormal);
			tone = Tokens::Text::ActionHover;
		}
		if (!enabled)
			tone = Tokens::Text::Disabled;
		const unsigned int mark = left + (span > contents[i] ? (span - contents[i]) / 2 : 0);
		DrawMark(mark, y + (height - SEGMENT_MARK_SIZE) / 2, SEGMENT_MARK_SIZE, i == chosen,
			(int)i == hovered);
		Texthook::Draw(mark + SEGMENT_MARK_SIZE + SEGMENT_LABEL_GAP, y + GetTextInset(), None, CHOICE_FONT,
			tone, "%s", options[i].c_str());
		// A line between this option and the one before it.
		if (i > 0)
			Boxhook::Draw(left, y, 1, height, Tokens::Fill::Edge, BTNormal);
	}
	Framehook::DrawEdge(x, y, across, height,
		!enabled ? Tokens::Fill::Rule : (IsFocusMarked() ? Tokens::Fill::Accent : Tokens::Fill::Edge));
	Unlock();
}

Radiohook::Radiohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
		const std::vector<std::string>& options) : Choicehook(group, x, y, value, options) {}

unsigned int Radiohook::GetXSize() {
	unsigned int widest = 0;
	for (const std::string& option : options)
		widest = (std::max)(widest, (unsigned int)Texthook::GetTextSize(option, CHOICE_FONT).x);
	return RADIO_MARK_SIZE + RADIO_LABEL_GAP + widest;
}

unsigned int Radiohook::GetYSize() {
	return (unsigned int)options.size() * RADIO_ROW_HEIGHT;
}

unsigned int Radiohook::GetTextInset() {
	return (RADIO_ROW_HEIGHT - BodyTextHeight) / 2;
}

int Radiohook::OptionAt(unsigned int x, unsigned int y) {
	if (x < GetX() || x >= GetX() + GetXSize() || y < GetY())
		return -1;
	const unsigned int row = (y - GetY()) / RADIO_ROW_HEIGHT;
	return row < options.size() ? (int)row : -1;
}

void Radiohook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const bool enabled = IsEnabled();
	const int hovered = Hovered();
	const unsigned int chosen = GetChosen();
	const unsigned int side = RADIO_MARK_SIZE;

	for (size_t i = 0; i < options.size(); i++) {
		const unsigned int x = GetX();
		const unsigned int y = GetY() + (unsigned int)i * RADIO_ROW_HEIGHT + (RADIO_ROW_HEIGHT - side) / 2;
		DrawMark(x, y, side, i == chosen, (int)i == hovered);

		const TextColor tone = !enabled ? Tokens::Text::Disabled :
			(i == chosen ? Tokens::Text::Selected :
			((int)i == hovered ? Tokens::Text::ActionHover : Tokens::Text::Action));
		Texthook::Draw(x + side + RADIO_LABEL_GAP,
			GetY() + (unsigned int)i * RADIO_ROW_HEIGHT + GetTextInset(), None, CHOICE_FONT, tone,
			"%s", options[i].c_str());
	}
	Unlock();
}
