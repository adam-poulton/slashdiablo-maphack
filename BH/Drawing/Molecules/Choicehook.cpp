#include "Choicehook.h"
#include <algorithm>
#include "../Basic/Boxhook/Boxhook.h"
#include "../Basic/Framehook/Framehook.h"
#include "../Basic/Texthook/Texthook.h"
#include "../Basic/Texthook/TextMetrics.h"

using namespace Drawing;

#define CHOICE_FONT			Tokens::Type::Body

// How deep the accent along the foot of the chosen segment is.
#define SEGMENT_MARK		2

// A radio's rows, and how far in from its mark's edge the dot of the chosen
// one is drawn.
#define RADIO_ROW_HEIGHT	16
#define RADIO_DOT_INSET		4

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
		const std::vector<std::string>& options) : Choicehook(group, x, y, value, options) {}

std::vector<unsigned int> Segmentedhook::Edges() {
	std::vector<unsigned int> edges;
	unsigned int at = 0;
	for (const std::string& option : options) {
		edges.push_back(at);
		at += (unsigned int)Texthook::GetTextSize(option, CHOICE_FONT).x + 2 * Tokens::Size::PadButton;
	}
	edges.push_back(at);
	return edges;
}

unsigned int Segmentedhook::GetXSize() {
	return Edges().back();
}

unsigned int Segmentedhook::GetTextInset() {
	return (Tokens::Size::Control - BodyTextHeight) / 2;
}

int Segmentedhook::OptionAt(unsigned int x, unsigned int y) {
	if (x < GetX() || y < GetY() || y >= GetY() + GetYSize())
		return -1;
	const std::vector<unsigned int> edges = Edges();
	for (size_t i = 0; i + 1 < edges.size(); i++)
		if (x - GetX() >= edges[i] && x - GetX() < edges[i + 1])
			return (int)i;
	return -1;
}

void Segmentedhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const unsigned int x = GetX(), y = GetY(), height = GetYSize();
	const std::vector<unsigned int> edges = Edges();
	const bool enabled = IsEnabled();
	const int hovered = Hovered();
	const unsigned int chosen = GetChosen();

	Boxhook::Draw(x, y, edges.back(), height, Tokens::Fill::Base, BTNormal);
	for (size_t i = 0; i + 1 < edges.size(); i++) {
		const unsigned int left = x + edges[i], width = edges[i + 1] - edges[i];
		TextColor tone = Tokens::Text::Action;
		if (i == chosen) {
			Boxhook::Draw(left, y, width, height, Tokens::Fill::Band, BTNormal);
			if (enabled)
				Boxhook::Draw(left, y + height - SEGMENT_MARK, width, SEGMENT_MARK,
					Tokens::Fill::Accent, BTNormal);
			tone = Tokens::Text::Selected;
		} else if ((int)i == hovered) {
			Boxhook::Draw(left, y, width, height, Tokens::Fill::Hover, BTNormal);
			tone = Tokens::Text::ActionHover;
		}
		if (!enabled)
			tone = Tokens::Text::Disabled;
		Texthook::Draw(left + width / 2, y + GetTextInset(), Center, CHOICE_FONT, tone, "%s",
			options[i].c_str());
		// A line between this option and the one before it.
		if (i > 0)
			Boxhook::Draw(left, y, 1, height, Tokens::Fill::Edge, BTNormal);
	}
	Framehook::DrawEdge(x, y, edges.back(), height,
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
		const int edge = !enabled ? Tokens::Fill::Rule :
			(i == chosen ? Tokens::Fill::Accent : ((int)i == hovered ? Tokens::Fill::Mark : Tokens::Fill::Edge));
		// A square with its corners taken off, which at this size reads as round.
		Boxhook::Draw(x + 2, y, side - 4, 1, edge, BTNormal);
		Boxhook::Draw(x + 2, y + side - 1, side - 4, 1, edge, BTNormal);
		Boxhook::Draw(x, y + 2, 1, side - 4, edge, BTNormal);
		Boxhook::Draw(x + side - 1, y + 2, 1, side - 4, edge, BTNormal);
		Boxhook::Draw(x + 1, y + 1, 1, 1, edge, BTNormal);
		Boxhook::Draw(x + side - 2, y + 1, 1, 1, edge, BTNormal);
		Boxhook::Draw(x + 1, y + side - 2, 1, 1, edge, BTNormal);
		Boxhook::Draw(x + side - 2, y + side - 2, 1, 1, edge, BTNormal);
		if (i == chosen)
			Boxhook::Draw(x + RADIO_DOT_INSET, y + RADIO_DOT_INSET, side - 2 * RADIO_DOT_INSET,
				side - 2 * RADIO_DOT_INSET, enabled ? Tokens::Fill::Accent : Tokens::Fill::Mark, BTNormal);

		const TextColor tone = !enabled ? Tokens::Text::Disabled :
			(i == chosen ? Tokens::Text::Selected :
			((int)i == hovered ? Tokens::Text::ActionHover : Tokens::Text::Action));
		Texthook::Draw(x + side + RADIO_LABEL_GAP,
			GetY() + (unsigned int)i * RADIO_ROW_HEIGHT + GetTextInset(), None, CHOICE_FONT, tone,
			"%s", options[i].c_str());
	}
	Unlock();
}
