#pragma once
#include <string>
#include <vector>
#include "../Hook.h"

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

		public:
			unsigned int GetChosen();
			void SetChosen(unsigned int option);

			bool IsFocusable() { return true; };
			bool OnFocusKey(bool up, BYTE key);
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);
	};

	// The options side by side in one edged bar, the chosen one on a band with
	// the accent along its foot. For two to four short options that are ways of
	// looking at one thing, where a dropdown would hide them.
	class Segmentedhook : public Choicehook {
		private:
			// Where each option starts, and after the last where the bar ends.
			std::vector<unsigned int> Edges();

		protected:
			int OptionAt(unsigned int x, unsigned int y);
			BYTE PreviousKey() { return VK_LEFT; };
			BYTE NextKey() { return VK_RIGHT; };

		public:
			Segmentedhook(HookGroup* group, unsigned int x, unsigned int y, unsigned int* value,
				const std::vector<std::string>& options);

			unsigned int GetXSize();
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
