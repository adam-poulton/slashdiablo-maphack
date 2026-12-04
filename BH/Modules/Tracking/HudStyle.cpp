#include "HudStyle.h"
#include "../../Drawing/Atoms/Texthook/TextMetrics.h"
#include "../../Drawing/MapIcon/MapIcon.h"
#include "../../Drawing/Molecules/Sliderhook/SliderRange.h"

using namespace Drawing;

namespace {
	// The game's plain face in three of its sizes. The engraved face is not used
	// for a HUD: it is drawn in the colours of its own art and has a cross for a
	// plus sign.
	struct Face {
		unsigned int font;
		int drop;
	};
	const Face kFaces[] = { { Tokens::Type::Caption, 0 }, { Tokens::Type::Body, 0 }, { 5, 1 } };
	static_assert(sizeof(kFaces) / sizeof(kFaces[0]) == HudStyle::SizeCount,
		"a font for every size");

	const Face& FaceOf(unsigned int textSize) {
		return kFaces[textSize < HudStyle::SizeCount ? textSize : HudStyle::SizeSmall];
	}

	// The small size's spacing, which makes one line of it as tall as a collapsed
	// window's title bar. The other sizes are spaced in proportion to it.
	const int kRowGap = 4;
	const int kLabelGap = 5;
	const int kGroupGap = 14;
	const int kSectionGap = 3;
	const int kPadding = 4;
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

const std::vector<TextColor>& OptionColors() {
	static const std::vector<TextColor> colors = [] {
		std::vector<TextColor> each;
		for (unsigned int color = 0; color < ColorNames().size(); color++)
			each.push_back(color == Black ? Tokens::Text::Value : (TextColor)color);
		return each;
	}();
	return colors;
}

unsigned int FontOf(unsigned int textSize) {
	return FaceOf(textSize).font;
}

int TextDropOf(unsigned int textSize) {
	return FaceOf(textSize).drop;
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
