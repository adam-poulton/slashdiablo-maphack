#pragma once

#include <string>
#include <vector>
#include "../../Hook.h"
#include "../../Motion/Motion.h"
#include "TabLayout.h"

namespace Drawing {
	// A tab is as tall as a row of controls, and its label is as far down it as
	// a row's text is, so a strip takes a row whole with its rule along the
	// row's foot.
	#define TAB_STRIP_HEIGHT	::Drawing::Tokens::Size::RowForm
	#define TAB_LABEL_TOP		6
	#define TAB_RULE_HEIGHT		1
	#define TAB_MARK_HEIGHT		2
	#define TAB_LABEL_PADDING	::Drawing::Tokens::Size::PadButton

	// A strip of tabs that turns between the sections of one part of a window:
	// smaller than the window's own tabs, and drawn so as not to be taken for
	// them or for a row of links.
	//
	// A rule runs under the whole strip, which is what ties it to what is shown
	// beneath. The tab whose section is showing stands on a band with a bright
	// mark along its foot, in white; the rest are in the colour of anything
	// else that is clicked, and take a fill under the mouse.
	//
	// The strip says which tab was clicked and draws whichever it is told is
	// showing: what a click comes to is the owner's to decide, on its own
	// thread.
	class Tabhook : public Hook {
		private:
			std::vector<std::string> labels;
			std::vector<bool> shown;
			unsigned int width;		// the strip's, or 0 for what its tabs come to
			bool fill;				// whether the tabs share that width equally
			unsigned int selected;
			int pressed;			// the tab the button went down on, -1 for none
			std::function<void(unsigned int)> onPicked;

			// Where the mark along the foot of the tab showing is drawn, and how
			// wide: it slides from the tab that was showing to the one that is,
			// and keeps to that tab as the strip is resized.
			Tween markAt, markWidth;
			unsigned int marked;	// the tab the mark was last drawn under

			std::vector<TabSpan> Spans();
			void Pick(int tab);
		public:
			Tabhook(HookGroup* group, unsigned int x, unsigned int y,
				const std::vector<std::string>& labels);

			// The width the rule under the strip runs, or 0 for no further than
			// the tabs. Each tab is as wide as its label and its padding unless
			// they are to fill the strip, which they then take up between them.
			void SetXSize(unsigned int newWidth) { Lock(); width = newWidth; Unlock(); };
			void SetFill(bool newFill) { Lock(); fill = newFill; Unlock(); };
			unsigned int GetXSize();
			unsigned int GetYSize() { return TAB_STRIP_HEIGHT; };

			// As wide as its tabs come to, each at its label and its padding.
			unsigned int GetNaturalXSize();
			void Resize(unsigned int newWidth, unsigned int height) { SetXSize(newWidth); };
			unsigned int GetTextInset() { return TAB_LABEL_TOP; };

			// A tab not shown takes no room, and the rest close up over it.
			void SetShown(unsigned int tab, bool show);

			unsigned int GetSelected() { return selected; };
			void SetSelected(unsigned int tab) { Lock(); selected = tab; Unlock(); };

			// What to do when a tab is clicked, told which. Run with the other
			// queued events. The strip goes on drawing the tab it was last told
			// is showing until it is told otherwise.
			void SetOnPicked(std::function<void(unsigned int)> handler) { Lock(); onPicked = handler; Unlock(); };

			bool OnLeftClick(bool up, unsigned int x, unsigned int y);

			// With the keyboard on the strip, the left and right arrows pick the
			// tab before or after the one showing, as a click on it would.
			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			void OnDraw();
	};
};
