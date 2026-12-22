#include "Tabhook.h"
#include "../../Atoms/Boxhook/Boxhook.h"
#include "../../Atoms/Texthook/Texthook.h"

namespace Drawing {

#define TAB_FONT			Tokens::Type::Body
#define TAB_MARK_COLOR		Tokens::Fill::Accent

Tabhook::Tabhook(HookGroup* group, unsigned int x, unsigned int y,
		const std::vector<std::string>& labels) :
	Hook(group, x, y), labels(labels), shown(labels.size(), true), width(0), fill(false), selected(0),
	pressed(-1), marked(0) {}

std::vector<TabSpan> Tabhook::Spans() {
	std::vector<unsigned int> widths;
	for (const std::string& label : labels)
		widths.push_back((unsigned int)Texthook::GetTextSize(label, TAB_FONT).x);
	return LayTabs(widths, shown, TAB_LABEL_PADDING, fill ? width : 0);
}

unsigned int Tabhook::GetXSize() {
	if (width > 0)
		return width;
	std::vector<TabSpan> spans = Spans();
	return spans.empty() ? 0 : spans.back().x + spans.back().width;
}

unsigned int Tabhook::GetNaturalXSize() {
	std::vector<unsigned int> widths;
	for (const std::string& label : labels)
		widths.push_back((unsigned int)Texthook::GetTextSize(label, TAB_FONT).x);
	std::vector<TabSpan> spans = LayTabs(widths, shown, TAB_LABEL_PADDING, 0);
	return spans.empty() ? 0 : spans.back().x + spans.back().width;
}

void Tabhook::SetShown(unsigned int tab, bool show) {
	Lock();
	if (tab < shown.size())
		shown[tab] = show;
	Unlock();
}

void Tabhook::Pick(int tab) {
	if (!onPicked)
		return;
	std::function<void(unsigned int)> told = onPicked;
	Post([told, tab]() { told((unsigned int)tab); });
}

void Tabhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();

	const unsigned int x = GetX(), y = GetY();
	const unsigned int body = TAB_STRIP_HEIGHT - TAB_MARK_HEIGHT;
	std::vector<TabSpan> spans = Spans();

	Boxhook::Draw(x, y + TAB_STRIP_HEIGHT - TAB_RULE_HEIGHT, GetXSize(), TAB_RULE_HEIGHT,
		Tokens::Fill::Rule, BTNormal);

	unsigned int mouseX = (unsigned int)Hook::GetMouseX(), mouseY = (unsigned int)Hook::GetMouseY();
	int hovered = IsHovered() ?
		TabAt(spans, mouseX - x) : -1;

	for (size_t i = 0; i < spans.size(); i++) {
		if (spans[i].width == 0)
			continue;
		const unsigned int left = x + spans[i].x;
		TextColor tone = Tokens::Text::Action;
		if (i == selected) {
			// The dimmed label could not be read on the band.
			Boxhook::Draw(left, y, spans[i].width, body,
				IsEnabled() ? Tokens::Fill::Band : Tokens::Fill::Raised, BTNormal);
			tone = Tokens::Text::Selected;
		} else if ((int)i == hovered) {
			Boxhook::Draw(left, y, spans[i].width, body, Tokens::Fill::Hover, BTNormal);
			tone = Tokens::Text::ActionHover;
		}
		if (!IsEnabled())
			tone = Tokens::Text::Disabled;
		Texthook::Draw(left + spans[i].width / 2, y + TAB_LABEL_TOP, Center, TAB_FONT, tone,
			"%s", labels[i].c_str());
	}

	if (selected < spans.size() && spans[selected].width > 0) {
		const bool sent = selected != marked;
		marked = selected;
		const int at = sent ? markAt.Toward((int)spans[selected].x) : markAt.Follow((int)spans[selected].x);
		const int wide = sent ? markWidth.Toward((int)spans[selected].width) :
			markWidth.Follow((int)spans[selected].width);
		Boxhook::Draw(x + (unsigned int)at, y + body, (unsigned int)wide, TAB_MARK_HEIGHT,
			TAB_MARK_COLOR, BTNormal);
	}

	Unlock();
}

// Claimed on the press so the release is paired back here, and acted on at the
// release, on the tab the press was on.
bool Tabhook::OnLeftClick(bool up, unsigned int x, unsigned int y) {
	if (!InRange(x, y))
		return false;
	Lock();
	int tab = TabAt(Spans(), x - GetX());
	if (!up) {
		pressed = tab;
	} else {
		if (tab >= 0 && tab == pressed)
			Pick(tab);
		pressed = -1;
	}
	Unlock();
	return true;
}

bool Tabhook::OnFocusKey(bool up, BYTE key) {
	if (key != VK_LEFT && key != VK_RIGHT)
		return false;
	if (up)
		return true;
	Lock();
	const int step = key == VK_LEFT ? -1 : 1;
	for (int tab = (int)selected + step; tab >= 0 && tab < (int)labels.size(); tab += step) {
		if (shown[tab]) {
			Pick(tab);
			break;
		}
	}
	Unlock();
	return true;
}

}
