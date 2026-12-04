#include "doctest.h"
#include "../BH/Drawing/Organisms/MenuPlace.h"

/*
 * Where a menu opens beside what it was opened by.
 */

using namespace Drawing::MenuPlace;

namespace {

const unsigned int Screen = 600, Menu = 68, Gap = 2;

}  // namespace

TEST_CASE("A menu opens on the side asked for, in line and a gap clear") {
	const Rect by(234, 300, 40, 15);
	const Point under = By(by, Menu, Gap, Screen, Under);
	CHECK(under.x == 234);
	CHECK(under.y == 317);
	const Point over = By(by, Menu, Gap, Screen, Over);
	CHECK(over.x == 234);
	CHECK(over.y + Menu + Gap == 300);
}

TEST_CASE("A menu with no room on the side asked for opens on the other") {
	const Point low = By(Rect(234, 560, 40, 15), Menu, Gap, Screen, Under);
	CHECK(low.y + Menu + Gap == 560);
	const Point high = By(Rect(234, 10, 40, 15), Menu, Gap, Screen, Over);
	CHECK(high.y == 27);
}

TEST_CASE("A menu fits where it reaches the edge of the screen exactly") {
	const Point under = By(Rect(0, Screen - Menu - Gap - 15, 40, 15), Menu, Gap, Screen, Under);
	CHECK(under.y + Menu == Screen);
	const Point over = By(Rect(0, Menu + Gap, 40, 15), Menu, Gap, Screen, Over);
	CHECK(over.y == 0);
}

TEST_CASE("A menu with room on neither side opens beside") {
	const Point at = By(Rect(100, 40, 40, 15), Menu, Gap, 100, Over);
	CHECK(at.x == 142);
}

TEST_CASE("The roomier side is the one the middle of the screen is on") {
	CHECK(RoomierSide(Rect(0, 547, 40, 15), Screen) == Over);
	CHECK(RoomierSide(Rect(0, 20, 40, 15), Screen) == Under);
}

TEST_CASE("What a menu was opened by holds its own pixels and no more") {
	const Rect by(10, 20, 30, 15);
	CHECK(by.Contains(10, 20));
	CHECK(by.Contains(39, 34));
	CHECK_FALSE(by.Contains(40, 20));
	CHECK_FALSE(by.Contains(10, 35));
	// A menu opened at a point was opened by nothing.
	CHECK_FALSE(Rect().Contains(0, 0));
}
