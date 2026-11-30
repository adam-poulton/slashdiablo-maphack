#include "Togglehook.h"
#include <algorithm>
#include "../../Basic/Boxhook/Boxhook.h"
#include "../../Basic/Texthook/Texthook.h"

namespace Drawing {

#define TOGGLE_FONT			Tokens::Type::Body
#define TOGGLE_ON_TEXT		"On"
#define TOGGLE_OFF_TEXT		"Off"

// Between the track's outside and the knob, and the edge round the track.
#define TOGGLE_KNOB_INSET	2
#define TOGGLE_EDGE			1

// The edge is one grey whichever way the switch is set, and the knob is that
// grey while off. On the fill it is a light grey from the top of the palette's
// ramp, short of white: the edge's grey does not stand clear of the fill.
#define TOGGLE_EDGE_COLOR	Tokens::Fill::Inactive
#define TOGGLE_KNOB_ON		Tokens::Fill::OnSuccess

Togglehook::Togglehook(HookGroup* group, unsigned int x, unsigned int y, bool* on) :
	Hook(group, x, y), state(on) {}

bool Togglehook::IsOn() {
	return *state;
}

void Togglehook::SetState(bool on) {
	Lock();
	*state = on;
	Unlock();
}

// As wide as the longer of its two words makes it, so it does not change size
// as it is switched.
unsigned int Togglehook::GetXSize() {
	unsigned int word = (std::max)(
		(unsigned int)Texthook::GetTextSize(TOGGLE_ON_TEXT, TOGGLE_FONT).x,
		(unsigned int)Texthook::GetTextSize(TOGGLE_OFF_TEXT, TOGGLE_FONT).x);
	return TOGGLE_WIDTH + TOGGLE_LABEL_GAP + word;
}

void Togglehook::DrawSwitch(unsigned int x, unsigned int y, unsigned int width,
		unsigned int height, bool on, int knobAt) {
	Boxhook::Draw(x, y, width, TOGGLE_EDGE, TOGGLE_EDGE_COLOR, BTNormal);
	Boxhook::Draw(x, y + height - TOGGLE_EDGE, width, TOGGLE_EDGE, TOGGLE_EDGE_COLOR, BTNormal);
	Boxhook::Draw(x, y, TOGGLE_EDGE, height, TOGGLE_EDGE_COLOR, BTNormal);
	Boxhook::Draw(x + width - TOGGLE_EDGE, y, TOGGLE_EDGE, height, TOGGLE_EDGE_COLOR, BTNormal);
	if (on && width > 2 * TOGGLE_EDGE && height > 2 * TOGGLE_EDGE)
		Boxhook::Draw(x + TOGGLE_EDGE, y + TOGGLE_EDGE, width - 2 * TOGGLE_EDGE,
			height - 2 * TOGGLE_EDGE, Tokens::Fill::Success, BTNormal);
	if (height <= 2 * TOGGLE_KNOB_INSET)
		return;
	unsigned int knob = height - 2 * TOGGLE_KNOB_INSET;
	unsigned int knobX = on ? x + width - TOGGLE_KNOB_INSET - knob : x + TOGGLE_KNOB_INSET;
	if (knobAt >= 0)
		knobX = x + (unsigned int)knobAt;
	Boxhook::Draw(knobX, y + TOGGLE_KNOB_INSET, knob, knob,
		on ? TOGGLE_KNOB_ON : TOGGLE_EDGE_COLOR, BTNormal);
}

void Togglehook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const bool on = IsOn();
	const bool hovered = IsHovered();
	// The fill says at once which way the switch is set, and the knob slides
	// across to say that it was just set.
	const int knobSide = TOGGLE_HEIGHT - 2 * TOGGLE_KNOB_INSET;
	const int knobEnd = on ? TOGGLE_WIDTH - TOGGLE_KNOB_INSET - knobSide : TOGGLE_KNOB_INSET;
	DrawSwitch(GetX(), GetY(), TOGGLE_WIDTH, TOGGLE_HEIGHT, on && IsEnabled(), knob.Toward(knobEnd));
	TextColor tone = !IsEnabled() ? Tokens::Text::Disabled :
		(hovered ? Tokens::Text::ActionHover : (on ? Tokens::Text::Selected : Tokens::Text::Muted));
	Texthook::Draw(GetX() + TOGGLE_WIDTH + TOGGLE_LABEL_GAP, GetY() + TOGGLE_LABEL_TOP, None,
		TOGGLE_FONT, tone, "%s", on ? TOGGLE_ON_TEXT : TOGGLE_OFF_TEXT);
	Unlock();
}

// Claimed on the press so the release is paired back here, and switched at the
// release.
bool Togglehook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	Lock();
	if (up)
		*state = !*state;
	if (up)
		Clicked();
	Unlock();
	return true;
}

}
