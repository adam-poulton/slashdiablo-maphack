#include "Buttonhook.h"
#include "../../Basic/Boxhook/Boxhook.h"
#include "../../Basic/Framehook/Framehook.h"
#include "../../Basic/Texthook/Texthook.h"
#include "../../Basic/Texthook/TextMetrics.h"
#include "../../../D2Ptrs.h"

namespace Drawing {

// The font a label is written in.
#define BUTTON_LABEL_FONT		Tokens::Type::Body

// What nothing is drawn in: a tertiary button has no fill until it is under the
// mouse, and no edge until the keyboard is on it.
#define BUTTON_NONE				(-1)

Buttonhook::Buttonhook(HookVisibility visibility, unsigned int x, unsigned int y,
		unsigned int size, Icons::Kind icon) :
	Hook(visibility, x, y), icon(icon), size(size), pressed(false), variant(Secondary),
	color(Tokens::Fill::Mark), hoverColor(Tokens::Fill::Lit) {}

Buttonhook::Buttonhook(HookGroup* group, unsigned int x, unsigned int y,
		unsigned int size, Icons::Kind icon) :
	Hook(group, x, y), icon(icon), size(size), pressed(false), variant(Secondary),
	color(Tokens::Fill::Mark), hoverColor(Tokens::Fill::Lit) {}

Buttonhook::Buttonhook(HookGroup* group, unsigned int x, unsigned int y,
		unsigned int height, std::string label) :
	Hook(group, x, y), icon(Icons::Filter), size(height), pressed(false), variant(Secondary),
	color(Tokens::Fill::Mark), hoverColor(Tokens::Fill::Lit), label(label) {}

unsigned int Buttonhook::GetXSize() {
	if (label.empty())
		return size;
	return Texthook::GetTextSize(label, BUTTON_LABEL_FONT).x + 2 * BUTTON_LABEL_PADDING;
}

void Buttonhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();

	const bool enabled = IsEnabled();
	const bool hovered = IsHovered();
	const bool down = pressed || IsPressed();
	const unsigned int width = GetXSize();

	// The fill, the edge and what is written or drawn on them, by what the
	// button is for and what is being done to it.
	int fill = down ? Tokens::Fill::Band : (hovered ? Tokens::Fill::Hover : Tokens::Fill::Base);
	int edge = Tokens::Fill::Edge;
	TextColor tone = hovered ? Tokens::Text::ActionHover : Tokens::Text::Action;
	unsigned int shade = hovered ? hoverColor : color;
	switch (variant) {
		case Primary:
			fill = down ? Tokens::Fill::AccentDim :
				(hovered ? Tokens::Fill::AccentLit : Tokens::Fill::Accent);
			edge = BUTTON_NONE;
			tone = Tokens::Text::OnAccent;
			shade = Tokens::Fill::Base;
			break;
		case Tertiary:
			if (!down && !hovered)
				fill = BUTTON_NONE;
			edge = BUTTON_NONE;
			break;
		case Danger:
			edge = Tokens::Fill::Danger;
			tone = Tokens::Text::Danger;
			shade = Tokens::Fill::Danger;
			break;
		default:
			break;
	}
	if (!enabled) {
		fill = variant == Tertiary ? BUTTON_NONE : Tokens::Fill::Base;
		edge = variant == Tertiary ? BUTTON_NONE : Tokens::Fill::Rule;
		tone = Tokens::Text::Disabled;
		shade = Tokens::Fill::Edge;
	}
	if (IsFocusMarked())
		edge = variant == Primary ? Tokens::Fill::Lit : Tokens::Fill::Accent;

	if (fill != BUTTON_NONE)
		Boxhook::Draw(GetX(), GetY(), width, size, fill, BTNormal);
	if (edge != BUTTON_NONE)
		Framehook::DrawEdge(GetX(), GetY(), width, size, edge);

	if (!label.empty()) {
		const unsigned int textHeight = BaselineOffset(BUTTON_LABEL_FONT);
		Texthook::Draw(GetX() + BUTTON_LABEL_PADDING,
			GetY() + (size > textHeight ? (size - textHeight) / 2 : 0), None,
			BUTTON_LABEL_FONT, tone, "%s", label.c_str());
		Unlock();
		return;
	}

	// The mark is drawn inside the edge rather than against it, and only where
	// the button is big enough to have an inside at all. A share of the button
	// rather than a fixed number of pixels, so a small button is not left with a
	// mark too small to read.
	unsigned int inset = size / BUTTON_ICON_DIVISOR;
	if (inset < BUTTON_ICON_MIN_INSET)
		inset = BUTTON_ICON_MIN_INSET;
	if (size > 2 * inset)
		Icons::Draw(icon, GetX() + inset, GetY() + inset, size - (2 * inset), (int)shade);

	Unlock();
}

// Claimed on the press so the release is paired back here, and acted on at the
// release, as every other control in the window is.
bool Buttonhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	if (up)
		Clicked();
	return true;
}

}
