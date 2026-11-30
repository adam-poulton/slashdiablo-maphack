#include "UITab.h"
#include "../Basic/Texthook/Texthook.h"
#include "../Basic/Boxhook/Boxhook.h"
#include "../../D2Ptrs.h"
#include <algorithm>

// How deep the accent along the foot of the tab in front is.
#define UI_TAB_MARK	2

using namespace Drawing;

UITab::~UITab() {
	ui->Lock();
	// Remove all hooks associated to the tab. Each one takes itself back out of
	// this list as it goes, so it is walked from the front rather than iterated:
	// an iterator would be invalidated by the very element it is standing on.
	while (Hooks.size() > 0)
		delete (*Hooks.begin());
	
	// Remove tab from list.
	ui->Tabs.remove(this);

}

unsigned int UITab::GetTabPos() { 
	unsigned int n = 0; 
	for(std::list<UITab*>::iterator it = ui->Tabs.begin(); it != ui->Tabs.end(); it++, n++)
		if ((*it) == this)
			return n;
	return 0;
}

void UITab::OnDraw() {
	// A window with one panel draws no tab row, so the panel's contents are all
	// there is to draw.
	if (ui->GetTabBandHeight() == 0) {
		for(std::list<Hook*>::iterator it = Hooks.begin(); it != Hooks.end(); it++)
			(*it)->OnDraw();
		return;
	}

	const unsigned int mouseX = (unsigned int)Hook::GetMouseX(), mouseY = (unsigned int)Hook::GetMouseY();
	const bool front = IsActive();
	const bool hovering = !front && IsHovering(mouseX, mouseY) && !ui->IsCoveredAt(mouseX, mouseY);

	if (front)
		for(std::list<Hook*>::iterator it = Hooks.begin(); it != Hooks.end(); it++)
			(*it)->OnDraw();

	// Kept inside the window's edge, which the first and the last tab reach.
	const unsigned int edge = ui->GetX() + 1, limit = ui->GetX() + ui->GetXSize() - 1;
	const unsigned int left = (std::max)(GetTabX(), edge);
	const unsigned int right = (std::min)(GetTabX() + GetTabSize(), limit);
	const unsigned int width = right > left ? right - left : 0;

	// The tab in front stands on a band with the accent along its foot, in
	// white; the rest are in the colour of what is clicked, on a fill of their
	// own under the mouse.
	if (front) {
		Boxhook::Draw(left, GetTabY(), width, TAB_HEIGHT - UI_TAB_MARK, Tokens::Fill::Band, BTNormal);
		Boxhook::Draw(left, GetTabY() + TAB_HEIGHT - UI_TAB_MARK, width, UI_TAB_MARK,
			Tokens::Fill::Accent, BTNormal);
	} else if (hovering) {
		Boxhook::Draw(left, GetTabY(), width, TAB_HEIGHT - 1, Tokens::Fill::Hover, BTNormal);
	}
	Texthook::Draw(GetTabX() + (GetTabSize() / 2), GetTabY() + 2, Center, Tokens::Type::Body,
		front ? Tokens::Text::Selected : hovering ? Tokens::Text::ActionHover : Tokens::Text::Action,
		"%s", name.c_str());
}
