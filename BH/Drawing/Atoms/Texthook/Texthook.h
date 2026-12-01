#pragma once
#include "../../../Constants.h"
#include "../../Hook.h"
#include <string>
#include <vector>

namespace Drawing {
	// What text cut short to fit ends in.
	#define TEXT_ELLIPSIS	".."

	class Texthook : public Hook {
		private:
			std::string text;//Text to be drawn.
			unsigned int font;//Determines which built-in diablo font to use.
			TextColor color, hoverColor, disabledColor;//Determines which color to use.

			//Whether the text is cut to the width whatever lays it out gives it,
			//and that width.
			bool fitted;
			unsigned int laidWidth;

			//The text as drawn: all of it, or as much as fits.
			std::string Shown();
		public:
			//Two Hook Initializations; one for basic hooks, one for grouped hooks.
			Texthook(HookVisibility visibility, unsigned int x, unsigned int y, std::string formatString, ...);
			Texthook(HookGroup* group, unsigned int x, unsigned int y, std::string formatString, ...);

			//Returns what D2 Font we are drawing with.
			unsigned int GetFont();

			//Sets what D2 Font to draw with
			void SetFont(unsigned int newFont);

		
			//Returns what D2 Color we are drawing with.
			TextColor GetColor();

			//Sets what D2 Color we are drawing with.
			void SetColor(TextColor newColor);


			//Returns what D2 Color we want when mouse is hovering over text, default is disabled.
			TextColor GetHoverColor();

			//Set what D2 Color we should draw with when hovered.
			void SetHoverColor(TextColor newHoverColor);


			//Returns what D2 Color we draw with while switched off.
			TextColor GetDisabledColor();

			//Sets what D2 Color to draw with while switched off. Settable because
			//one colour for every disabled hook leaves a disabled hook unable to
			//say anything else about itself.
			void SetDisabledColor(TextColor newDisabledColor);


			//Returns what text we are drawing
			std::string GetText();

			//Set what text you want drawn
			void SetText(std::string formatString, ...);

			//Cuts the text to the room it is given, ending in TEXT_ELLIPSIS, rather
			//than running past it: for a name of any length on a line with other
			//things. It still asks for the room the whole of it would take.
			void SetFitted(bool fit) { Lock(); fitted = fit; Unlock(); };
			unsigned int GetNaturalXSize();
			void Resize(unsigned int width, unsigned int height) { Lock(); laidWidth = width; Unlock(); };

			//Determine the pixel length of the text.
			unsigned int GetXSize();

			//Determine the pixel height of the text.
			unsigned int GetYSize();

			//Text that is clicked takes the keyboard as a button does.
			bool IsFocusable() { return HasOnClick(); };

			//Draw the text.
			void OnDraw();

			//Checks if we've been clicked on and calls the handler if so.
			bool OnLeftClick(bool up, unsigned int x, unsigned int y);

			//Checks if we've been clicked on and calls the handler if so.
			bool OnRightClick(bool up, unsigned int x, unsigned int y);

			//Handy function to have!
			static POINT GetTextSize(std::string text, unsigned int font);

			// The text broken into lines no wider than the width, on spaces where
			// it can. A Texthook is one line and knows nothing about wrapping, so
			// wrapped text is drawn as several of them.
			static std::vector<std::string> Wrap(const std::string& text,
				unsigned int width, unsigned int font);

			// The same number of lines, each about as long as the others, where
			// Wrap() would fill every line but the last and leave that one a
			// word or two. For text set centred, where the stray word shows.
			static std::vector<std::string> WrapBalanced(const std::string& text,
				unsigned int width, unsigned int font);

			// The text cut down until it is no wider than the width, ending in
			// TEXT_ELLIPSIS where anything was cut, or "" where not even that fits.
			static std::string Fit(const std::string& text, unsigned int width,
				unsigned int font);
			static POINT GetTextSize(wchar_t* text, unsigned int font);

			//Static draw text function
			static bool Draw(unsigned int x, unsigned int y, int align, unsigned int font, TextColor color, std::string text, ...);
			static bool Draw(unsigned int x, unsigned int y, int align, unsigned int font, TextColor color, wchar_t* text, ...);
	};
};