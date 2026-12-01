#pragma once
#include <string>
#include "../Hook.h"

namespace Drawing {
	// Space kept either side of a badge's word and above and below it.
	#define BADGE_PADDING_X		::Drawing::Tokens::Space::XS
	#define BADGE_PADDING_Y		2

	// A word or a number on a fill of its own, small beside the text it sits
	// with: how many of something there are, or that an account is in use. It
	// says something about what is next to it and is never clicked.
	//
	// The tone is what kind of thing it says: nothing in particular, something
	// to notice, something that is so, or something that is wrong.
	class Badgehook : public Hook {
		public:
			enum Tone { Neutral, Accent, Success, Danger };

		private:
			std::string text;
			Tone tone;

		public:
			Badgehook(HookGroup* group, unsigned int x, unsigned int y, std::string text,
				Tone tone = Neutral);

			std::string GetText() { return text; };
			void SetText(std::string newText) { Lock(); text = newText; Unlock(); };
			void SetTone(Tone newTone) { Lock(); tone = newTone; Unlock(); };

			unsigned int GetXSize();
			unsigned int GetYSize();
			void OnDraw();

			// The same badge drawn at a place, for a row of a list to carry one
			// without a hook of its own. Returns how wide it was drawn.
			static unsigned int Paint(unsigned int x, unsigned int y, const std::string& text,
				Tone tone);
			static unsigned int WidthOf(const std::string& text);
			static unsigned int Height();
	};
};
