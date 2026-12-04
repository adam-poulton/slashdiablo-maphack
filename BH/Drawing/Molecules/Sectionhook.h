#pragma once
#include <string>
#include "../Hook.h"
#include "../Motion/Fold.h"

namespace Drawing {
	// How far down a section's heading its text is drawn, which is where a form's
	// rows have theirs.
	#define SECTION_TEXT_TOP	6

	// Heads a part of a form and folds it away: an arrow and what the part is of,
	// as GroupStyle draws them, then a line to the far edge. A click anywhere
	// along it turns the fold, and so do the keys that fold a group of a list.
	//
	// What it hides is controls rather than things to count, so a folded one says
	// no number.
	class Sectionhook : public Hook {
		private:
			std::string text;
			Fold* fold;
			unsigned int xSize;

		public:
			Sectionhook(HookGroup* group, const std::string& text, Fold* fold);

			unsigned int GetXSize() { return xSize; };
			unsigned int GetYSize() { return Tokens::Size::RowForm; };
			unsigned int GetNaturalXSize();
			void Resize(unsigned int width, unsigned int height) { Lock(); xSize = width; Unlock(); };
			unsigned int GetTextInset() { return SECTION_TEXT_TOP; };

			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
			void OnDraw();
	};
};