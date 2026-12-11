#include "HudSamplehook.h"
#include "PlacedHud.h"

using namespace Drawing;

namespace {
	// What a HUD of names and figures is shown saying, and one of lines. The
	// words are what the settings call the colours they are drawn in.
	const char* const kName = "Name";
	const char* const kFigure = "123";
	const char* const kLine = "Text";
}

HudSamplehook::HudSamplehook(HookGroup* group, const HudStyle::Style* style, bool figures) :
	Hook(group, 0, 0), style(style), figures(figures) {
	block.size.width = 0;
	block.size.height = 0;
}

HudStyle::Style HudSamplehook::Shown() {
	HudStyle::Style shown = *style;
	if (!IsEnabled())
		shown.labelColor = shown.valueColor = (unsigned int)Tokens::Text::Disabled;
	return shown;
}

void HudSamplehook::Measure() {
	HudBlock::Row row;
	if (figures) {
		row.push_back(HudBlock::Label(kName));
		row.push_back(HudBlock::Value(kFigure));
	} else {
		row.push_back(HudBlock::Value(kLine));
	}
	Lock();
	block = PlacedHud::Arrange({ { row } }, Shown());
	Unlock();
}

void HudSamplehook::OnDraw() {
	if (!IsActive())
		return;
	Lock();
	PlacedHud::DrawBlock(block, (int)GetX(), (int)GetY(), Shown());
	Unlock();
}
