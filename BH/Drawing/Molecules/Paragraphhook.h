#pragma once
#include <string>
#include <vector>
#include "../../Constants.h"
#include "../Hook.h"
#include "../Tokens/Tokens.h"

namespace Drawing {
	// From the top of one line of a paragraph to the top of the next.
	#define PARAGRAPH_LINE_HEIGHT	12

	// Text of any length, all of it shown: broken on to as many lines as it needs
	// in the width it is given, and as tall as they come to.
	class Paragraphhook : public Hook {
		private:
			std::string text;
			TextColor color;
			unsigned int width;
			std::vector<std::string> lines;		// as broken for that width
			size_t firstShown, mostShown;

			static std::vector<std::string> Break(const std::string& text, unsigned int width);
			static unsigned int HeightOf(size_t lines);

		public:
			Paragraphhook(HookGroup* group, unsigned int x, unsigned int y, const std::string& text,
				TextColor color = Tokens::Text::Body);

			void SetText(const std::string& newText);

			// How many lines it is broken on to, and which of them are drawn, each in
			// the place it has with all of them: for a box the paragraph scrolls
			// through.
			unsigned int GetLineCount() { return (unsigned int)lines.size(); };
			void ShowLines(unsigned int first, unsigned int count) {
				Lock();
				firstShown = first;
				mostShown = count;
				Unlock();
			};

			unsigned int GetXSize() { return width; };
			unsigned int GetYSize() { return HeightOf(lines.size()); };
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetHeightFor(unsigned int wide);
			void Resize(unsigned int newWidth, unsigned int height);
			void OnDraw();
	};
};
