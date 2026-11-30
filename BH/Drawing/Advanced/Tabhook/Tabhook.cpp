#include "Tabhook.h"
#include "../../Basic/Boxhook/Boxhook.h"
#include "../../Basic/Texthook/Texthook.h"
#include "../../Basic/Texthook/TextMetrics.h"

namespace Drawing {

#define TAB_FONT			0
#define TAB_MARK_COLOR		0x0D	// gold

Tabhook::Tabhook(HookGroup* group, unsigned int x, unsigned int y,
		const std::vector<std::string>& labels) :
	Hook(group, x, y), labels(labels), shown(labels.size(), true), width(0), fill(false), selected(0),
	pressed(-1), picked(-1) {}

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

// The label is centred in what of the tab is above its mark.
unsigned int Tabhook::GetTextInset() {
	const unsigned int room = TAB_STRIP_HEIGHT - TAB_MARK_HEIGHT;
	const unsigned int text = BaselineOffset(TAB_FONT);
	return room > text ? (room - text) / 2 : 0;
}

void Tabhook::SetShown(unsigned int tab, bool show) {
	Lock();
	if (tab < shown.size())
		shown[tab] = show;
	Unlock();
}

int Tabhook::TakePicked() {
	Lock();
	int tab = picked;
	picked = -1;
	Unlock();
	return tab;
}

void Tabhook::OnDraw() {
	if (!IsActive())
		return;
	Lock();

	const unsigned int x = GetX(), y = GetY();
	const unsigned int body = TAB_STRIP_HEIGHT - TAB_MARK_HEIGHT;
	std::vector<TabSpan> spans = Spans();

	Boxhook::Draw(x, y + TAB_STRIP_HEIGHT - TAB_RULE_HEIGHT, GetXSize(), TAB_RULE_HEIGHT,
		UI_SURFACE_BAND, BTNormal);

	unsigned int mouseX = (unsigned int)Hook::GetMouseX(), mouseY = (unsigned int)Hook::GetMouseY();
	int hovered = IsEnabled() && InRange(mouseX, mouseY) && !IsCoveredAt(mouseX, mouseY) ?
		TabAt(spans, mouseX - x) : -1;

	for (size_t i = 0; i < spans.size(); i++) {
		if (spans[i].width == 0)
			continue;
		const unsigned int left = x + spans[i].x;
		TextColor tone = Gold;
		if (i == selected) {
			Boxhook::Draw(left, y, spans[i].width, body, UI_SURFACE_BAND, BTNormal);
			Boxhook::Draw(left, y + body, spans[i].width, TAB_MARK_HEIGHT, TAB_MARK_COLOR,
				BTNormal);
			tone = White;
		} else if ((int)i == hovered) {
			Boxhook::Draw(left, y, spans[i].width, body, UI_SURFACE_WELL, BTNormal);
			tone = Tan;
		}
		if (!IsEnabled())
			tone = DISABLED_TEXT_COLOR;
		Texthook::Draw(left + spans[i].width / 2, y + GetTextInset(), Center, TAB_FONT, tone,
			"%s", labels[i].c_str());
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
			picked = tab;
		pressed = -1;
	}
	Unlock();
	return true;
}

}
