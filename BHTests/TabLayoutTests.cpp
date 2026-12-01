#include "doctest.h"
#include <vector>
#include "../BH/Drawing/Molecules/Tabhook/TabLayout.h"

/*
 * Where the tabs of a strip are laid, and which of them a point is on.
 */

using namespace Drawing;

TEST_CASE("Tabs with no width to fill are each as wide as their label and its padding") {
	std::vector<TabSpan> spans = LayTabs({ 30, 20, 40 }, { true, true, true }, 9, 0);
	REQUIRE(spans.size() == 3);
	CHECK(spans[0].x == 0);
	CHECK(spans[0].width == 48);
	CHECK(spans[1].x == 48);
	CHECK(spans[1].width == 38);
	CHECK(spans[2].x == 86);
	CHECK(spans[2].width == 58);
}

TEST_CASE("Tabs filling a width each take their label and an equal share of the rest") {
	// 100 of labels in 198 leaves 98: 24 each, and the two left over to the first two.
	std::vector<TabSpan> spans = LayTabs({ 30, 20, 40, 10 }, { true, true, true, true }, 9, 198);
	CHECK(spans[0].width == 55);
	CHECK(spans[1].width == 45);
	CHECK(spans[2].width == 64);
	CHECK(spans[3].width == 34);
	CHECK(spans[3].x + spans[3].width == 198);
}

TEST_CASE("Labels too long for the width they fill share it equally") {
	std::vector<TabSpan> spans = LayTabs({ 60, 50, 40 }, { true, true, true }, 9, 100);
	CHECK(spans[0].width == 34);
	CHECK(spans[1].width == 33);
	CHECK(spans[2].width == 33);
	CHECK(spans[2].x + spans[2].width == 100);
}

TEST_CASE("A tab not shown takes no room and the rest close up over it") {
	std::vector<TabSpan> natural = LayTabs({ 30, 20, 40 }, { true, false, true }, 9, 0);
	CHECK(natural[1].width == 0);
	CHECK(natural[2].x == 48);

	std::vector<TabSpan> filled = LayTabs({ 30, 20, 40 }, { true, false, true }, 9, 100);
	CHECK(filled[0].width == 45);
	CHECK(filled[1].width == 0);
	CHECK(filled[2].x == 45);
	CHECK(filled[2].width == 55);
}

TEST_CASE("A point is on the tab it falls in, and on none past the last") {
	std::vector<TabSpan> spans = LayTabs({ 30, 20, 40 }, { true, false, true }, 9, 0);
	CHECK(TabAt(spans, 0) == 0);
	CHECK(TabAt(spans, 47) == 0);
	CHECK(TabAt(spans, 48) == 2);
	CHECK(TabAt(spans, 105) == 2);
	CHECK(TabAt(spans, 106) == -1);
}

TEST_CASE("A strip with nothing shown has nothing to be on") {
	std::vector<TabSpan> spans = LayTabs({ 30, 20 }, { false, false }, 9, 80);
	CHECK(spans[0].width == 0);
	CHECK(spans[1].width == 0);
	CHECK(TabAt(spans, 10) == -1);
}
