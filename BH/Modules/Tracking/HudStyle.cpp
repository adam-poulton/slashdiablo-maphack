#include "HudStyle.h"
#include <algorithm>
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/MapIcon/MapIcon.h"
#include "../../Drawing/Molecules/Sliderhook/SliderRange.h"

using namespace Drawing;

namespace {
	// The game's plain face in three of its sizes. The game's engraved
	// face is not used for a HUD: it is drawn in the colours of its own art and has a cross for a
	// plus sign.
	struct Face {
		unsigned int font;
		int drop;
	};
	const Face kFaces[] = { { Tokens::Type::Caption, 0 }, { Tokens::Type::Body, 0 }, { 5, 1 } };
	static_assert(sizeof(kFaces) / sizeof(kFaces[0]) == HudStyle::SizeCount,
		"a font for every size");

	// The small capitals D2GL writes its minimap's clock in, in three of D2GL's own
	// font numbers, which come after the game's. The middle one is the clock's.
	const Face kMinimapFaces[] = { { 20, 7 }, { 19, 8 }, { 14, 13 } };
	static_assert(sizeof(kMinimapFaces) / sizeof(kMinimapFaces[0]) == HudStyle::SizeCount,
		"a font for every size");

	const Face& FaceOf(unsigned int textSize, bool minimapFont) {
		const Face* const faces = minimapFont ? kMinimapFaces : kFaces;
		return faces[textSize < HudStyle::SizeCount ? textSize : HudStyle::SizeSmall];
	}

	// The small size's spacing, which makes one line of it as tall as a collapsed
	// window's title bar. The other sizes are spaced in proportion to it.
	const int kRowGap = 4;
	const int kLabelGap = 5;
	const int kGroupGap = 14;
	const int kSectionGap = 3;
	const int kPadding = 4;

	// What begins a colour code, which is this and a character that names a
	// TextColor.
	const char* const kColorCode = "\377c";
	char CodeOf(TextColor color) {
		return (char)('0' + color);
	}

	// A rainbow's bands from the right end of the text leftwards, so that it reads
	// from red to purple, and how it moves.
	const TextColor kRainbowBands[] = { Purple, Blue, Green, Yellow, Orange, Red };
	const size_t kRainbowBandCount = sizeof(kRainbowBands) / sizeof(kRainbowBands[0]);
	const size_t kRainbowBandLetters = 2;
	const unsigned long long kRainbowStepMs = 80;
}

namespace HudStyle {

const std::vector<std::string>& SizeNames() {
	static const std::vector<std::string> names = { "Small", "Medium", "Large" };
	return names;
}

const std::vector<std::string>& ColorNames() {
	static const std::vector<std::string> names = {
		"White", "Red", "Green", "Blue", "Gold", "Gray", "Black", "Tan", "Orange",
		"Yellow", "Dark green", "Purple",
	};
	return names;
}

const std::vector<std::string>& RainbowColorNames() {
	static const std::vector<std::string> names = [] {
		std::vector<std::string> each = ColorNames();
		each.push_back("Rainbow");
		return each;
	}();
	return names;
}

std::string RainbowText(const std::string& text, unsigned int step) {
	const size_t end = (std::min)(text.find(kColorCode), text.length());
	const size_t period = kRainbowBandCount * kRainbowBandLetters;

	std::string colored;
	TextColor current = Disabled;
	for (size_t at = 0; at < end; at++) {
		const size_t letter = (end - 1 - at + step % period) % period;
		const TextColor band = kRainbowBands[letter / kRainbowBandLetters];
		if (text[at] != ' ' && band != current) {
			colored += kColorCode;
			colored += CodeOf(band);
			current = band;
		}
		colored += text[at];
	}
	return colored + text.substr(end);
}

unsigned int RainbowStep(unsigned long long milliseconds) {
	return (unsigned int)(milliseconds / kRainbowStepMs);
}

const std::vector<TextColor>& OptionColors() {
	static const std::vector<TextColor> colors = [] {
		std::vector<TextColor> each;
		for (unsigned int color = 0; color < ColorNames().size(); color++)
			each.push_back(color == Black ? Tokens::Text::Value : (TextColor)color);
		return each;
	}();
	return colors;
}

unsigned int FontOf(unsigned int textSize, bool minimapFont) {
	return FaceOf(textSize, minimapFont).font;
}

int TextDropOf(unsigned int textSize, bool minimapFont) {
	return FaceOf(textSize, minimapFont).drop;
}

TextColor ColorOf(unsigned int color) {
	return color < ColorNames().size() ? (TextColor)color : White;
}

unsigned int SnapBackground(unsigned int percent) {
	return SliderRange(0, BackgroundMax, BackgroundStep).Snap(percent);
}

unsigned int PaletteColor(unsigned int color, unsigned int otherwise) {
	return color < MapIcon::PaletteSize ? color : otherwise;
}

HudBlock::Metrics MetricsOf(unsigned int textSize) {
	const int height = (int)BaselineOffset(FontOf(textSize));
	const auto scaled = [height](int gap) {
		constexpr int small = (int)BaselineOffset(Tokens::Type::Caption);
		return (gap * height + small / 2) / small;
	};

	HudBlock::Metrics metrics;
	metrics.textHeight = height;
	metrics.rowGap = scaled(kRowGap);
	metrics.labelGap = scaled(kLabelGap);
	metrics.groupGap = scaled(kGroupGap);
	metrics.sectionGap = scaled(kSectionGap);
	metrics.padding = scaled(kPadding);
	return metrics;
}

}
