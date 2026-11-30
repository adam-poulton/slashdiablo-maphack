#include "UITab.h"
#include "../Basic/Texthook/Texthook.h"
#include "../Basic/Framehook/Framehook.h"
#include "../../D2Ptrs.h"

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

	bool isHovering = IsHovering(Hook::GetMouseX(), Hook::GetMouseY());

	if (IsActive())
		for(std::list<Hook*>::iterator it = Hooks.begin(); it != Hooks.end(); it++)
			(*it)->OnDraw();
	else
		Framehook::Draw(GetTabX(), GetTabY(), GetTabSize(), TAB_HEIGHT, Tokens::Fill::Base, BTNormal);
	Texthook::Draw(GetTabX() + (GetTabSize() / 2), GetTabY() + 2, Center, Tokens::Type::Body,
		IsActive() ? Tokens::Text::Muted :
		isHovering ? Tokens::Text::ActionHover : Tokens::Text::Action,
		"%s", name.c_str());
}