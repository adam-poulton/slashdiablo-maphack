#include "doctest.h"
#include "Modules/ScreenInfo/AutomapCorner.h"

/*
 * Where the automap's lines stand in the corner: where they always have while it
 * is theirs alone, and clear of what else is drawn there when it is not.
 */

using AutomapCorner::Neighbours;
using AutomapCorner::PlaceOf;

static const int kWidth = 1344;
static const HudBlock::Size kBlock = { 200, 100 };
static const int kPadding = 8;

TEST_CASE("the automap's first line is 6 down and 10 in with nothing behind it") {
	const HudBlock::Point at = PlaceOf(kBlock, kPadding, false, kWidth, Neighbours());
	CHECK(at.x + kBlock.width - kPadding == kWidth - 10);
	CHECK(at.y + kPadding == 6);
}

TEST_CASE("a background is kept off the edges of the screen") {
	const HudBlock::Point at = PlaceOf(kBlock, kPadding, true, kWidth, Neighbours());
	CHECK(at.x + kBlock.width == kWidth - 3);
	CHECK(at.y == 3);
}

TEST_CASE("the lines go under cGuard's line") {
	Neighbours neighbours;
	neighbours.cGuard = true;
	CHECK(PlaceOf(kBlock, kPadding, false, kWidth, neighbours).y ==
		PlaceOf(kBlock, kPadding, false, kWidth, Neighbours()).y + 16);
}

TEST_CASE("the lines go under the clock, whatever is behind them") {
	Neighbours neighbours;
	neighbours.clock = true;
	CHECK(PlaceOf(kBlock, kPadding, true, kWidth, neighbours).y >= 15);
	CHECK(PlaceOf(kBlock, kPadding, false, kWidth, neighbours).y + kPadding >= 15);
}

TEST_CASE("the lines go under the minimap, however tall it is") {
	Neighbours neighbours;
	neighbours.clock = neighbours.minimap = true;
	for (int height : { 100, 140, 200 }) {
		neighbours.minimapHeight = height;
		// The frame is from 18 down, and 3 wide above and below the map.
		const HudBlock::Point at = PlaceOf(kBlock, kPadding, true, kWidth, neighbours);
		CHECK(at.y == 18 + height + 6 + 3);
		CHECK(at.x + kBlock.width == kWidth - 5);
	}
}

TEST_CASE("lines over the minimap start inside its frame") {
	Neighbours neighbours;
	neighbours.clock = neighbours.minimap = neighbours.overMinimap = true;
	neighbours.minimapHeight = 140;
	const HudBlock::Point at = PlaceOf(kBlock, kPadding, true, kWidth, neighbours);
	CHECK(at.y == 18 + 3);
	CHECK(at.x + kBlock.width == kWidth - 5 - 3);
}
