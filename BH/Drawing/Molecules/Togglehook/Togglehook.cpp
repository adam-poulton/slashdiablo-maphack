#include "Togglehook.h"
#include <algorithm>
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Framehook/Framehook.h"

namespace Drawing {

#define TOGGLE_FONT			Tokens::Type::Body
#define TOGGLE_ON_TEXT		"On"
#define TOGGLE_OFF_TEXT		"Off"

// Between the track's outside and the knob, all round.
#define TOGGLE_KNOB_INSET	2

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

void Togglehook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const unsigned int x = GetX(), y = GetY();
	const bool on = IsOn();
	const bool enabled = IsEnabled();
	const bool lit = enabled && IsHovered();

	// The fill says at once which way the switch is set, and the knob slides
	// across to say that it was just set.
	if (on) {
		Boxhook::Draw(x, y, TOGGLE_WIDTH, TOGGLE_HEIGHT,
			!enabled ? Tokens::Fill::Band : (lit ? Tokens::Fill::AccentLit : Tokens::Fill::Accent), BTNormal);
	} else {
		Boxhook::Draw(x, y, TOGGLE_WIDTH, TOGGLE_HEIGHT, Tokens::Fill::Base, BTNormal);
		Framehook::DrawEdge(x, y, TOGGLE_WIDTH, TOGGLE_HEIGHT,
			!enabled ? Tokens::Fill::Rule : (lit ? Tokens::Fill::Mark : Tokens::Fill::Edge));
	}
	const int knobSide = TOGGLE_HEIGHT - 2 * TOGGLE_KNOB_INSET;
	const int knobEnd = on ? TOGGLE_WIDTH - TOGGLE_KNOB_INSET - knobSide : TOGGLE_KNOB_INSET;
	const int knobFill = on ? (enabled ? Tokens::Fill::Base : Tokens::Fill::Mark) :
		(!enabled ? Tokens::Fill::Rule : (lit ? Tokens::Fill::Lit : Tokens::Fill::Mark));
	Boxhook::Draw(x + knob.Toward(knobEnd), y + TOGGLE_KNOB_INSET, knobSide, knobSide, knobFill, BTNormal);

	TextColor tone = !enabled ? Tokens::Text::Disabled :
		(lit ? Tokens::Text::ActionHover : (on ? Tokens::Text::Selected : Tokens::Text::Muted));
	Texthook::Draw(x + TOGGLE_WIDTH + TOGGLE_LABEL_GAP, y + TOGGLE_LABEL_TOP, None,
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
