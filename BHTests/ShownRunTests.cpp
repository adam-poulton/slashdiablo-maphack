#include "doctest.h"
#include <string>
#include "Drawing/Molecules/Inputhook/ShownRun.h"

/*
 * Which part of a long text its box shows.
 *
 * Measured in a font where an 'i' is 3 pixels wide, a space 2, and anything else
 * 10, so that a count of characters is never the answer.
 */

using Drawing::FirstShown;
using Drawing::RunWidth;
using Drawing::ShownLength;

static RunWidth Widths(const std::string& text, unsigned int* asked = nullptr) {
	return [text, asked](unsigned int from, unsigned int length) {
		REQUIRE(from + length <= text.size());
		if (asked)
			(*asked)++;
		unsigned int width = 0;
		for (unsigned int i = from; i < from + length; i++)
			width += text[i] == 'i' ? 3 : (text[i] == ' ' ? 2 : 10);
		return width;
	};
}

static unsigned int Shown(const std::string& text, unsigned int from, unsigned int room) {
	return ShownLength((unsigned int)text.size(), from, room, Widths(text));
}

static unsigned int First(const std::string& text, unsigned int from, unsigned int caret,
		unsigned int room) {
	return FirstShown((unsigned int)text.size(), from, caret, room, Widths(text));
}

TEST_CASE("a box shows the characters that fit, whatever each is wide") {
	CHECK(Shown("WWWWW", 0, 50) == 5);
	CHECK(Shown("WWWWW", 0, 49) == 4);
	CHECK(Shown("iiiiiiiiiiiiiiiiiiii", 0, 60) == 20);
	CHECK(Shown("iiiiiiiiiiiiiiiiiiii", 0, 59) == 19);
	CHECK(Shown("WiWiWi", 1, 26) == 4);
	CHECK(Shown("WWW", 0, 9) == 0);
	CHECK(Shown("WWW", 0, 0) == 0);
}

TEST_CASE("a box shows nothing from past the end of its text") {
	CHECK(Shown("", 0, 50) == 0);
	CHECK(Shown("WW", 2, 50) == 0);
	CHECK(Shown("WW", 7, 50) == 0);
}

TEST_CASE("every length of text is cut where it stops fitting") {
	for (unsigned int length = 0; length < 70; length++)
		for (unsigned int fit = 0; fit < 70; fit++)
			CHECK(Shown(std::string(length, 'W'), 0, fit * 10 + 5) == (fit < length ? fit : length));
}

TEST_CASE("a long text is measured a few times, and not once a character") {
	std::string text(4000, 'W');
	unsigned int asked = 0;
	CHECK(ShownLength(4000, 0, 300, Widths(text, &asked)) == 30);
	CHECK(asked < 10);
	asked = 0;
	CHECK(FirstShown(4000, 0, 4000, 300, Widths(text, &asked)) == 3970);
	CHECK(asked < 50);
}

TEST_CASE("a caret in view leaves the text where it is") {
	CHECK(First("WWWWWWWWWW", 3, 3, 40) == 3);
	CHECK(First("WWWWWWWWWW", 3, 5, 40) == 3);
	CHECK(First("WWWWWWWWWW", 3, 7, 40) == 3);
}

TEST_CASE("a caret past either end is brought just into view") {
	CHECK(First("WWWWWWWWWW", 3, 8, 40) == 4);
	CHECK(First("WWWWWWWWWW", 0, 10, 40) == 6);
	CHECK(First("WWWWWWWWWW", 3, 2, 40) == 2);
	CHECK(First("WWWWWWWWWW", 3, 0, 40) == 0);
	// Two wide letters scrolled off make room for more than two narrow ones.
	CHECK(First("WWWWiiiiii", 0, 10, 40) == 2);
	// And one wide letter takes more than one narrow one's room.
	CHECK(First("iiiiiiiiiiW", 0, 11, 31) == 3);
}

TEST_CASE("text comes back from the left as what is after it gets shorter") {
	CHECK(First("WWWWWW", 6, 6, 40) == 2);
	CHECK(First("WWWW", 3, 4, 40) == 0);
	CHECK(First("WWWW", 9, 9, 40) == 0);
	CHECK(First("", 5, 0, 40) == 0);
}

TEST_CASE("a box too narrow for a character still has its caret somewhere") {
	CHECK(First("WWW", 0, 2, 5) == 2);
	CHECK(First("WWW", 0, 2, 0) == 2);
}
