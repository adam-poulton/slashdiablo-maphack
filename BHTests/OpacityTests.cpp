#include "doctest.h"
#include "Drawing/Opacity/Opacity.h"

/*
 * What an opacity is drawn as. The case that matters most is the default: a
 * colour at full opacity has to reach the game by exactly the call it always
 * did, so nobody who never touches the slider sees anything change.
 */

using namespace Drawing;

TEST_CASE("a line at full opacity is drawn by the call it always was") {
	CHECK(Opacity::LineAlpha(100) == 0xFFFFFFFF);
	CHECK(Opacity::LineAlpha(250) == 0xFFFFFFFF);
}

TEST_CASE("a see-through line's alpha is its share of 0xFF, rounded") {
	CHECK(Opacity::LineAlpha(50) == 0x80);
	CHECK(Opacity::LineAlpha(25) == 0x40);
	CHECK(Opacity::LineAlpha(10) == 26);
	CHECK(Opacity::LineAlpha(0) == 0);
}

TEST_CASE("a line short of full opacity is never drawn opaque") {
	CHECK(Opacity::LineAlpha(99) < 0xFF);
}

TEST_CASE("a box takes the quarter nearest its opacity") {
	const unsigned int opaque = 5;
	CHECK(Opacity::BoxMode(25, opaque) == 0);
	CHECK(Opacity::BoxMode(50, opaque) == 1);
	CHECK(Opacity::BoxMode(75, opaque) == 2);
	CHECK(Opacity::BoxMode(37, opaque) == 0);
	CHECK(Opacity::BoxMode(38, opaque) == 1);
	CHECK(Opacity::BoxMode(87, opaque) == 2);
	CHECK(Opacity::BoxMode(88, opaque) == opaque);
	CHECK(Opacity::BoxMode(5, opaque) == 0);
}

TEST_CASE("a box at full opacity keeps the mode it is drawn in") {
	CHECK(Opacity::BoxMode(100, 5) == 5);
	CHECK(Opacity::BoxMode(100, 7) == 7);
	CHECK(Opacity::BoxMode(400, 7) == 7);
}

TEST_CASE("an opacity from the config lands on one the colour can be drawn at") {
	CHECK(Opacity::Snap(100, Opacity::Smooth) == 100);
	CHECK(Opacity::Snap(42, Opacity::Smooth) == 40);
	CHECK(Opacity::Snap(43, Opacity::Smooth) == 45);
	CHECK(Opacity::Snap(0, Opacity::Smooth) == 10);
	CHECK(Opacity::Snap(500, Opacity::Smooth) == 100);
	CHECK(Opacity::Snap(60, Opacity::Quarters) == 50);
	CHECK(Opacity::Snap(63, Opacity::Quarters) == 75);
	CHECK(Opacity::Snap(0, Opacity::Quarters) == 25);
}
