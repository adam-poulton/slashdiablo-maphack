#pragma once
#include <string>
#include <vector>
#include "../../Constants.h"
#include "../../Drawing/Tokens/Tokens.h"
#include "HudBlock.h"

// What a HUD is drawn in: how large its text is, what colours it is written in,
// and what is behind it. Every HUD has a style of its own and
// offers it as the same settings (see HudStyleSettings.h).
namespace HudStyle {
	// Each size is one of the game's own fonts, as the game has no other way to
	// draw text larger.
	enum TextSize { SizeSmall, SizeMedium, SizeLarge, SizeCount };

	struct Style {
		unsigned int textSize;		// a TextSize
		unsigned int labelColor;	// a TextColor: what names a figure
		unsigned int valueColor;	// a TextColor, or Rainbow: the figure
		unsigned int background;	// percent opaque, in quarters, 0 for none
		unsigned int backgroundColor;	// an index into the palette
		unsigned int borderColor;		// likewise: round the background, as opaque as it
		bool minimapFont;				// in the font of D2GL's minimap, which only its HD text has
	};

	// What a background and its border are drawn in until they are changed.
	constexpr unsigned int StandardBackground = Drawing::Tokens::Fill::Base;
	constexpr unsigned int StandardBorder = Drawing::Tokens::Fill::Edge;

	// How a HUD of names and figures is drawn until it is changed: small, the
	// figures standing out from their names, on a panel half see-through.
	constexpr Style Standard = { SizeSmall, Drawing::Tokens::Text::Muted,
		Drawing::Tokens::Text::Body, 50, StandardBackground, StandardBorder, false };

	const std::vector<std::string>& SizeNames();

	// The colours text can be given, in the order of TextColor, so an index is the
	// colour. They are the run of it from White to Purple, which has no gaps.
	// Disabled is outside the run, being the lack of a colour, and so is Silver,
	// which is four past Purple with numbers between that TextColor has no name
	// for.
	const std::vector<std::string>& ColorNames();

	// Not a colour of the game's: text whose letters are each in one of them, in
	// bands that move along it. It is the number after the last of ColorNames(),
	// and its name is after theirs in RainbowColorNames(), for a HUD that offers it.
	constexpr unsigned int Rainbow = Purple + 1;
	const std::vector<std::string>& RainbowColorNames();

	// The text with the game's colour codes in it that draw it as a rainbow, the
	// bands a letter further right at each step. They are counted from the right
	// end, so they line up down lines that stand against a right edge. A line's own
	// colour code wins from where it is.
	std::string RainbowText(const std::string& text, unsigned int step);

	// The step the bands are at now, the same for everything drawn in a frame.
	unsigned int RainbowStep(unsigned long long milliseconds);

	// What each colour's name is drawn in: the colour itself, except for black,
	// which cannot be read on a window's black panel and is drawn in what a name
	// with no colour of its own is.
	const std::vector<TextColor>& OptionColors();

	// The font a size is drawn in, and the text colour a chosen colour is. A number
	// outside the list is taken as the first in it.
	unsigned int FontOf(unsigned int textSize, bool minimapFont = false);
	TextColor ColorOf(unsigned int color);

	// How far below the top of its line text of a size is drawn. The largest font
	// stands high in its line, and would be nearer the top of a panel than the
	// bottom. The minimap's font has no line of the game's to stand in, so this is
	// all of the way down to its baseline.
	int TextDropOf(unsigned int textSize, bool minimapFont = false);

	// A background is none at all or a box in quarters, which is as finely as the
	// game draws one see-through.
	constexpr unsigned int BackgroundMax = 100;
	constexpr unsigned int BackgroundStep = 25;

	// A background from a config file, which anybody can edit, put on the nearest
	// one that can be drawn.
	unsigned int SnapBackground(unsigned int percent);

	// A colour of the palette from such a file: `otherwise` where the palette has
	// no such colour.
	unsigned int PaletteColor(unsigned int color, unsigned int otherwise);

	// How text of a size is spaced, whichever font it is in, with everything but `width`, which only the
	// game can say. The clear space grows with the text.
	HudBlock::Metrics MetricsOf(unsigned int textSize);
}
