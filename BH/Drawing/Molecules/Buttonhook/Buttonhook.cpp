#include "Buttonhook.h"
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Framehook/Framehook.h"
#include "../../Atoms/Texthook/Texthook.h"
#include "../../Atoms/Texthook/TextMetrics.h"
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

namespace {

// What a button is drawn in: its fill and its edge, either of which may be
// nothing, the colour of its label and the colour of its mark.
struct Look {
	int fill, edge;
	TextColor tone;
	unsigned int shade;
};

// By what the button is for and what is being done to it.
Look LookOf(Buttonhook::Variant variant, bool enabled, bool hovered, bool down, bool focused,
		unsigned int color, unsigned int hoverColor) {
	Look look = {
		down ? Tokens::Fill::Band : (hovered ? Tokens::Fill::Hover : Tokens::Fill::Base),
		Tokens::Fill::Edge,
		hovered ? Tokens::Text::ActionHover : Tokens::Text::Action,
		hovered ? hoverColor : color
	};
	switch (variant) {
		case Buttonhook::Primary:
			look.fill = down ? Tokens::Fill::AccentDeep :
				(hovered ? Tokens::Fill::AccentDimLit : Tokens::Fill::AccentDim);
			look.edge = BUTTON_NONE;
			look.tone = Tokens::Text::OnAccent;
			look.shade = Tokens::Fill::Lit;
			break;
		case Buttonhook::Tertiary:
			if (!down && !hovered)
				look.fill = BUTTON_NONE;
			look.edge = BUTTON_NONE;
			break;
		case Buttonhook::Danger:
			look.edge = Tokens::Fill::Danger;
			look.tone = Tokens::Text::Danger;
			look.shade = Tokens::Fill::Danger;
			break;
		default:
			break;
	}
	if (!enabled) {
		look.fill = variant == Buttonhook::Tertiary ? BUTTON_NONE : Tokens::Fill::Base;
		look.edge = variant == Buttonhook::Tertiary ? BUTTON_NONE : Tokens::Fill::Rule;
		look.tone = Tokens::Text::Disabled;
		look.shade = Tokens::Fill::Edge;
	}
	if (focused)
		look.edge = variant == Buttonhook::Primary ? Tokens::Fill::Lit : Tokens::Fill::Accent;
	return look;
}

void PaintBack(unsigned int x, unsigned int y, unsigned int width, unsigned int height,
		const Look& look) {
	if (look.fill != BUTTON_NONE)
		Boxhook::Draw(x, y, width, height, look.fill, BTNormal);
	if (look.edge != BUTTON_NONE)
		Framehook::DrawEdge(x, y, width, height, look.edge);
}

void PaintLabel(unsigned int x, unsigned int y, unsigned int height, const std::string& label,
		TextColor tone) {
	const unsigned int textHeight = BaselineOffset(BUTTON_LABEL_FONT);
	Texthook::Draw(x + BUTTON_LABEL_PADDING, y + (height > textHeight ? (height - textHeight) / 2 : 0),
		None, BUTTON_LABEL_FONT, tone, "%s", label.c_str());
}

}	// namespace

void Buttonhook::Paint(unsigned int x, unsigned int y, unsigned int width, unsigned int height,
		const std::string& label, Variant variant, bool hovered, bool down) {
	const Look look = LookOf(variant, true, hovered, down, false, Tokens::Fill::Mark, Tokens::Fill::Lit);
	PaintBack(x, y, width, height, look);
	PaintLabel(x, y, height, label, look.tone);
}

void Buttonhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();

	const unsigned int width = GetXSize();
	const Look look = LookOf(variant, IsEnabled(), IsHovered(), pressed || IsPressed(),
		IsFocusMarked(), color, hoverColor);
	PaintBack(GetX(), GetY(), width, size, look);

	if (!label.empty()) {
		PaintLabel(GetX(), GetY(), size, label, look.tone);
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
		Icons::Draw(icon, GetX() + inset, GetY() + inset, size - (2 * inset), (int)look.shade);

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
