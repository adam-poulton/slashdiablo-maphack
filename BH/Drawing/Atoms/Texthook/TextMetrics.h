#pragma once
#include "../../Tokens/Tokens.h"

namespace Drawing {

// How far below the top of a line of text in each of the game's fonts it is
// drawn from: D2WIN_DrawText places text by its baseline.
constexpr unsigned int BaselineOffset(unsigned int font) {
	constexpr unsigned int offsets[] = {10, 11, 18, 24, 10, 13, 7, 13, 10, 12, 8, 8, 7, 12};
	return font < sizeof(offsets) / sizeof(offsets[0]) ? offsets[font] : 0;
}

// How tall a line of body text is. A constant of its own, and signed, so that a
// size worked out from it folds as one worked out from a literal does.
constexpr int BodyTextHeight = (int)BaselineOffset(Tokens::Type::Body);

// The rows of a line of body text its capitals cover, counted from the line's
// top, as D2GL's HD text draws them at the scale players use (1.0 to 1.1). The
// game's own renderer draws them from row 0 on the same baseline, so text
// centred on these sits a row low there.
constexpr int BodyCapTop = -2;
constexpr int BodyCapBottom = 7;

// How far below the top of a band `height` rows tall a line of text is drawn
// for the band to sit evenly around it: on its capitals for body text, and on
// its whole line for any other font.
constexpr unsigned int TextInset(unsigned int font, unsigned int height) {
	if (font == (unsigned int)Tokens::Type::Body) {
		constexpr int span = BodyCapBottom - BodyCapTop + 1;
		int inset = ((int)height - span) / 2 - BodyCapTop;
		return inset > 0 ? (unsigned int)inset : 0;
	}
	unsigned int line = BaselineOffset(font);
	return height > line ? (height - line) / 2 : 0;
}

}
