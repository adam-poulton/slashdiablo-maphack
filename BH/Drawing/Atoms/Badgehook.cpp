#include "Badgehook.h"
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Texthook/TextMetrics.h"

using namespace Drawing;

// Written small, so a badge is seen to belong to the text beside it.
#define BADGE_FONT	Tokens::Type::Caption

Badgehook::Badgehook(HookGroup* group, unsigned int x, unsigned int y, std::string text,
		Tone tone) : Hook(group, x, y), text(text), tone(tone) {}

unsigned int Badgehook::WidthOf(const std::string& text) {
	return (unsigned int)Texthook::GetTextSize(text, BADGE_FONT).x + 2 * BADGE_PADDING_X;
}

unsigned int Badgehook::GetXSize() {
	return text.empty() ? 0 : WidthOf(text);
}

unsigned int Badgehook::Height() {
	return BaselineOffset(BADGE_FONT) + 2 * BADGE_PADDING_Y;
}

unsigned int Badgehook::GetYSize() {
	return Height();
}

unsigned int Badgehook::Paint(unsigned int x, unsigned int y, const std::string& text, Tone tone) {
	if (text.empty())
		return 0;
	int fill = Tokens::Fill::Band;
	TextColor ink = Tokens::Text::Body;
	if (tone == Accent) {
		fill = Tokens::Fill::AccentDim;
		ink = Tokens::Text::OnAccent;
	} else if (tone == Success) {
		fill = Tokens::Fill::Success;
	} else if (tone == Danger) {
		fill = Tokens::Fill::Danger;
	}
	const unsigned int width = WidthOf(text);
	Boxhook::Draw(x, y, width, Height(), fill, BTNormal);
	Texthook::Draw(x + BADGE_PADDING_X, y + BADGE_PADDING_Y, None, BADGE_FONT, ink, "%s", text.c_str());
	return width;
}

void Badgehook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	Paint(GetX(), GetY(), text, tone);
	Unlock();
}
