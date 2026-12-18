#pragma once
#include <string>
#include <vector>
#include "../Hook.h"
#include "Tabhook/TabLayout.h"

namespace Drawing {
	// The square a radio's mark is drawn in, and the space between it and the
	// word after it.
	#define RADIO_MARK_SIZE		12
	#define RADIO_LABEL_GAP		::Drawing::Tokens::Space::S

	// One of a few things, all of them on show, chosen with a click. Two looks
	// over one behaviour: the value is which option is chosen, a click on an
	// option chooses it, and with the keyboard on the control the arrows move
	// the choice.
	//
	// A dropdown does the same job for more options than there is room to lay
	// out, at the cost of a click to see them.
	class Choicehook : public Hook {
		protected:
			std::vector<std::string> options;
			unsigned int* value;
			int pressed;	// the option the button went down on, -1 for none

			Choicehook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
				const std::vector<std::string>& options);

			// The option a point is on, or -1 for none.
			virtual int OptionAt(unsigned int x, unsigned int y) = 0;

			// Which arrows move the choice back and on.
			virtual BYTE PreviousKey() = 0;
			virtual BYTE NextKey() = 0;

			int Hovered();

			// The round mark ahead of an option, filled for the one chosen.
			void DrawMark(unsigned int x, unsigned int y, unsigned int side, bool chosen, bool hovered);

		public:
			unsigned int GetChosen();
			void SetChosen(unsigned int option);

			// The same choices said another way, as where each has a count after it.
			void SetOptions(const std::vector<std::string>& newOptions) { Lock(); options = newOptions; Unlock(); };

			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
	};

	// The options side by side in one edged bar, each after a round mark that is
	// filled for the one chosen, which is also on a band. The marks are what tell
	// it from a strip of tabs, which turns a page where this sets a value. For two
	// to four short options, where a dropdown would hide them.
	class Segmentedhook : public Choicehook {
		private:
			unsigned int width;		// what the options fill, or 0 for no more than they need
			bool fill;

			// What an option draws in its segment: its mark and its word.
			std::vector<unsigned int> Contents();
			std::vector<TabSpan> Spans();

		protected:
			int OptionAt(unsigned int x, unsigned int y);
			BYTE PreviousKey() { return VK_LEFT; };
			BYTE NextKey() { return VK_RIGHT; };

		public:
			Segmentedhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
				const std::vector<std::string>& options);

			// Whether the options take up the width the bar is given between them, as
			// the tabs of a strip do, for a bar in line with others as wide as it.
			void SetFill(bool newFill) { Lock(); fill = newFill; Unlock(); };
			void Resize(unsigned int newWidth, unsigned int height) { Lock(); width = newWidth; Unlock(); };

			unsigned int GetXSize();
			unsigned int GetNaturalXSize();
			unsigned int GetYSize() { return Tokens::Size::Control; };
			unsigned int GetTextInset();
			bool MarksOwnFocus() { return true; };
			void OnDraw();
	};

	// The options one under another, each after a round mark that is filled for
	// the one chosen. For a choice whose options want a line each.
	class Radiohook : public Choicehook {
		protected:
			int OptionAt(unsigned int x, unsigned int y);
			BYTE PreviousKey() { return VK_UP; };
			BYTE NextKey() { return VK_DOWN; };

		public:
			Radiohook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
				const std::vector<std::string>& options);

			unsigned int GetXSize();
			unsigned int GetYSize();
			unsigned int GetTextInset();
			void OnDraw();
	};
};
