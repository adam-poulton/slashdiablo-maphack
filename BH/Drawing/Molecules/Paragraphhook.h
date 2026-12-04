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

			static std::vector<std::string> Break(const std::string& text, unsigned int width);
			static unsigned int HeightOf(size_t lines);

		public:
			Paragraphhook(HookGroup* group, unsigned int x, unsigned int y, const std::string& text,
				TextColor color = Tokens::Text::Body);

			void SetText(const std::string& newText);

			unsigned int GetXSize() { return width; };
			unsigned int GetYSize() { return HeightOf(lines.size()); };
			unsigned int GetNaturalXSize() { return 0; };
			unsigned int GetHeightFor(unsigned int wide);
			void Resize(unsigned int newWidth, unsigned int height);
			void OnDraw();
	};
};
