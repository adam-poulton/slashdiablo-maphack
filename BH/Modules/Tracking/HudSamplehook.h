#pragma once
#include "../../Drawing/Hook.h"
#include "HudBlock.h"
#include "HudStyle.h"

// A HUD's style shown as the HUD draws it: a name and a figure, or a line, in
// the style's size and colours on its background. For a row that stands for the
// whole of the style. It hears nothing, and switched off its words are grey.
//
// As large as the style makes it, which is known only once text has been
// measured: whoever lays it out calls Measure() first, on the thread that draws.
class HudSamplehook : public Drawing::Hook {
	private:
		const HudStyle::Style* style;
		bool figures;
		HudBlock::Block block;

		// The style as the sample draws it.
		HudStyle::Style Shown();

	public:
		HudSamplehook(Drawing::HookGroup* group, const HudStyle::Style* style, bool figures);

		void Measure();

		unsigned int GetXSize() { return (unsigned int)block.size.width; };
		unsigned int GetYSize() { return (unsigned int)block.size.height; };
		void OnDraw();
};
