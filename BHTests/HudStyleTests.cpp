#include "doctest.h"
#include <set>
#include "Modules/Tracking/HudStyle.h"
#include "Drawing/Atoms/Texthook/TextMetrics.h"

/*
 * What a HUD's style comes to: which font a size is, that a chosen colour is the
 * one its name says, and what a config file edited by hand can do to either.
 */

using namespace Drawing;

TEST_CASE("each size is a font of its own, each taller than the last") {
	REQUIRE(HudStyle::SizeNames().size() == HudStyle::SizeCount);
	CHECK(HudStyle::FontOf(HudStyle::SizeSmall) == Tokens::Type::Caption);
	CHECK(HudStyle::FontOf(HudStyle::SizeMedium) == Tokens::Type::Body);
	for (unsigned int size = 1; size < HudStyle::SizeCount; size++) {
		CHECK(BaselineOffset(HudStyle::FontOf(size)) >
			BaselineOffset(HudStyle::FontOf(size - 1)));
	}
}

TEST_CASE("a size there is none of is the small one") {
	CHECK(HudStyle::FontOf(HudStyle::SizeCount) == HudStyle::FontOf(HudStyle::SizeSmall));
	CHECK(HudStyle::FontOf(0xFFFFFFFF) == HudStyle::FontOf(HudStyle::SizeSmall));
	CHECK(HudStyle::TextDropOf(HudStyle::SizeCount) == HudStyle::TextDropOf(HudStyle::SizeSmall));
}

TEST_CASE("the minimap's font has every size too, none of them a font of the game's") {
	std::set<unsigned int> fonts;
	for (unsigned int size = 0; size < HudStyle::SizeCount; size++) {
		fonts.insert(HudStyle::FontOf(size, true));
		CHECK(HudStyle::FontOf(size, true) > 13);
		// Its baseline is in the line the spacing leaves for the text.
		CHECK(HudStyle::TextDropOf(size, true) > 0);
		CHECK(HudStyle::TextDropOf(size, true) <= HudStyle::MetricsOf(size).textHeight);
		// Text is drawn from its baseline less this, which has to be nothing for
		// the drop to be all of the way down.
		CHECK(BaselineOffset(HudStyle::FontOf(size, true)) == 0);
	}
	CHECK(fonts.size() == HudStyle::SizeCount);
	CHECK(HudStyle::FontOf(HudStyle::SizeCount, true) == HudStyle::FontOf(HudStyle::SizeSmall, true));
}

TEST_CASE("a colour's place in the list is the colour") {
	const std::vector<std::string>& names = HudStyle::ColorNames();
	REQUIRE(names.size() == Purple + 1);
	CHECK(names[White] == "White");
	CHECK(names[Red] == "Red");
	CHECK(names[Green] == "Green");
	CHECK(names[Blue] == "Blue");
	CHECK(names[Gold] == "Gold");
	CHECK(names[Grey] == "Gray");
	CHECK(names[Black] == "Black");
	CHECK(names[Tan] == "Tan");
	CHECK(names[Orange] == "Orange");
	CHECK(names[Yellow] == "Yellow");
	CHECK(names[DarkGreen] == "Dark green");
	CHECK(names[Purple] == "Purple");
	for (unsigned int color = 0; color < names.size(); color++)
		CHECK(HudStyle::ColorOf(color) == (TextColor)color);
	CHECK(std::set<std::string>(names.begin(), names.end()).size() == names.size());
}

TEST_CASE("a number that is not in the list of colours is white") {
	CHECK(HudStyle::ColorOf(Purple + 1) == White);
	CHECK(HudStyle::ColorOf(Silver) == White);
	CHECK(HudStyle::ColorOf((unsigned int)Disabled) == White);
}

TEST_CASE("each colour's name is drawn in it, and black's in one that can be read") {
	const std::vector<TextColor>& colors = HudStyle::OptionColors();
	REQUIRE(colors.size() == HudStyle::ColorNames().size());
	for (unsigned int color = 0; color < colors.size(); color++) {
		if (color == Black)
			CHECK(colors[color] == Tokens::Text::Value);
		else
			CHECK(colors[color] == (TextColor)color);
	}
}

TEST_CASE("rainbow is the one name after the colours, and no colour of the game's") {
	const std::vector<std::string>& names = HudStyle::RainbowColorNames();
	const std::vector<std::string>& colors = HudStyle::ColorNames();
	REQUIRE(names.size() == colors.size() + 1);
	CHECK(std::vector<std::string>(names.begin(), names.end() - 1) == colors);
	CHECK(names[HudStyle::Rainbow] == "Rainbow");
	CHECK(HudStyle::ColorOf(HudStyle::Rainbow) == White);
}

TEST_CASE("a rainbow reads from red to purple in bands of two letters") {
	CHECK(HudStyle::RainbowText("abcdefghijkl", 0) ==
		"\377c1ab\377c8cd\377c9ef\377c2gh\377c3ij\377c;kl");
	CHECK(HudStyle::RainbowText("", 3) == "");
}

TEST_CASE("a rainbow moves a letter to the right at each step, and comes round") {
	CHECK(HudStyle::RainbowText("abcdefghijkl", 1) ==
		"\377c;a\377c1bc\377c8de\377c9fg\377c2hi\377c3jk\377c;l");
	CHECK(HudStyle::RainbowText("abcdefghijkl", 12) == HudStyle::RainbowText("abcdefghijkl", 0));
	CHECK(HudStyle::RainbowText("ab", 0xFFFFFFFF).length() > 2);

	CHECK(HudStyle::RainbowStep(0) == 0);
	CHECK(HudStyle::RainbowStep(79) == 0);
	CHECK(HudStyle::RainbowStep(80) == 1);
}

TEST_CASE("a rainbow's bands line up at the right end of lines of any length") {
	CHECK(HudStyle::RainbowText("kl", 0) == "\377c;kl");
	CHECK(HudStyle::RainbowText("ijkl", 0) == "\377c3ij\377c;kl");
}

TEST_CASE("a space in a rainbow takes up a letter's place and no code") {
	CHECK(HudStyle::RainbowText("a  b", 0) == "\377c3a  \377c;b");
}

TEST_CASE("a line's own colour code wins over the rainbow from where it is") {
	CHECK(HudStyle::RainbowText("ab\377c5cd", 0) == "\377c;ab\377c5cd");
	CHECK(HudStyle::RainbowText("\377c5cd", 4) == "\377c5cd");
}

TEST_CASE("a background is none or a quarter, whatever the file says") {
	for (unsigned int percent : { 0, 25, 50, 75, 100 })
		CHECK(HudStyle::SnapBackground(percent) == percent);
	CHECK(HudStyle::SnapBackground(12) == 0);
	CHECK(HudStyle::SnapBackground(13) == 25);
	CHECK(HudStyle::SnapBackground(60) == 50);
	CHECK(HudStyle::SnapBackground(88) == 100);
	CHECK(HudStyle::SnapBackground(5000) == 100);
}

TEST_CASE("a colour the palette does not have is the one there was") {
	CHECK(HudStyle::PaletteColor(0, 7) == 0);
	CHECK(HudStyle::PaletteColor(255, 7) == 255);
	CHECK(HudStyle::PaletteColor(256, 7) == 7);
	CHECK(HudStyle::PaletteColor(0xFFFFFFFF, 7) == 7);
}

TEST_CASE("a HUD nobody has changed is small, in grey and white, on half a background") {
	CHECK(HudStyle::Standard.textSize == HudStyle::SizeSmall);
	CHECK(HudStyle::Standard.labelColor == Grey);
	CHECK(HudStyle::Standard.valueColor == White);
	CHECK(HudStyle::Standard.background == 50);
	CHECK_FALSE(HudStyle::Standard.minimapFont);
	CHECK(HudStyle::Standard.backgroundColor == (unsigned int)Tokens::Fill::Base);
	CHECK(HudStyle::Standard.borderColor == (unsigned int)Tokens::Fill::Edge);

	const HudBlock::Metrics metrics = HudStyle::MetricsOf(HudStyle::SizeSmall);
	CHECK(metrics.textHeight == 7);
	CHECK(metrics.rowGap == 4);
	CHECK(metrics.labelGap == 5);
	CHECK(metrics.groupGap == 14);
	CHECK(metrics.sectionGap == 3);
	CHECK(metrics.padding == 4);
}

TEST_CASE("the clear space grows with the text") {
	// The automap's lines, in the medium size, are 16 pixels apart.
	const HudBlock::Metrics medium = HudStyle::MetricsOf(HudStyle::SizeMedium);
	CHECK(medium.textHeight + medium.rowGap == 16);

	for (unsigned int size = 1; size < HudStyle::SizeCount; size++) {
		const HudBlock::Metrics smaller = HudStyle::MetricsOf(size - 1);
		const HudBlock::Metrics larger = HudStyle::MetricsOf(size);
		CHECK(larger.rowGap > smaller.rowGap);
		CHECK(larger.labelGap > smaller.labelGap);
		CHECK(larger.groupGap > smaller.groupGap);
		CHECK(larger.sectionGap > smaller.sectionGap);
		CHECK(larger.padding > smaller.padding);
	}
}
