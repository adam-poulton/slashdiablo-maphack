#include "Sectionhook.h"
#include "../GroupStyle.h"
#include "../Atoms/Boxhook/Boxhook.h"
#include "../Atoms/Dividerhook.h"
#include "../Atoms/Texthook/Texthook.h"
#include "../Atoms/Texthook/TextMetrics.h"

using namespace Drawing;

// Between the text and the line after it.
#define SECTION_LINE_GAP	Tokens::Space::M

Sectionhook::Sectionhook(HookGroup* group, const std::string& text, Fold* fold) :
		Hook(group, 0, 0), text(text), fold(fold), xSize(0) {
	SetOnClick([fold]() { fold->Toggle(); });
}

unsigned int Sectionhook::GetNaturalXSize() {
	return GroupLabelOffset() + (unsigned int)Texthook::GetTextSize(text, Tokens::Type::Body).x;
}

bool Sectionhook::OnFocusKey(bool up, BYTE key) {
	if (key != VK_LEFT && key != VK_RIGHT)
		return Hook::OnFocusKey(up, key);
	if (!up) {
		Fold* turned = fold;
		const bool shut = key == VK_LEFT;
		Post([turned, shut]() { turned->SetFolded(shut); });
	}
	return true;
}

bool Sectionhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	if (up)
		Clicked();
	return true;
}

void Sectionhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	const unsigned int x = GetX(), y = GetY();
	DrawGroupMarker(x, y + SECTION_TEXT_TOP, BodyTextHeight, fold->IsFolded());
	Texthook::Draw(x + GroupLabelOffset(), y + SECTION_TEXT_TOP, None, Tokens::Type::Body,
		IsHovered() ? Tokens::Text::HeadingHover : Tokens::Text::Heading, "%s", text.c_str());
	const unsigned int line = GetNaturalXSize() + SECTION_LINE_GAP;
	if (xSize > line)
		Boxhook::Draw(x + line, y + (GetYSize() - DIVIDER_WIDTH) / 2, xSize - line, DIVIDER_WIDTH,
			Tokens::Fill::Rule, BTNormal);
	Unlock();
}