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

TEST_CASE("A submenu opens to the right of its menu, with their edges one line") {
	const Point at = Beside(Rect(100, 200, 90, 52), 218, 140, 80, 1, 800, Screen);
	CHECK(at.x == 189);
	CHECK(at.y == 218);
	// The last column it can open in and still end on the screen.
	CHECK(Beside(Rect(571, 200, 90, 52), 218, 140, 80, 1, 800, Screen).x == 660);
}

TEST_CASE("A submenu with no room on the right opens on the left") {
	CHECK(Beside(Rect(572, 200, 90, 52), 218, 140, 80, 1, 800, Screen).x == 433);
	// With room on neither side it stays where it is looked for first.
	CHECK(Beside(Rect(60, 200, 90, 52), 218, 140, 80, 1, 200, Screen).x == 149);
}

TEST_CASE("A submenu that would run off the foot of the screen is moved up") {
	CHECK(Beside(Rect(100, 500, 90, 52), 520, 140, 80, 1, 800, Screen).y == 520);
	CHECK(Beside(Rect(100, 501, 90, 52), 521, 140, 80, 1, 800, Screen).y == 520);
	CHECK(Beside(Rect(100, 500, 90, 52), 520, 140, 700, 1, 800, Screen).y == 0);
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
