#include "doctest.h"
#include "Drawing/Molecules/Inputhook/CaretStops.h"

/*
 * Where a click in a text box puts the caret.
 *
 * The game's fonts are proportional, so the stops are not evenly spaced and the
 * answer cannot be had by dividing the click by a character width.
 */

using Drawing::NearestCaretStop;

// "Wil": a wide letter, then two narrow ones.
static std::vector<int> Wil() {
	return { 0, 12, 15, 18 };
}

TEST_CASE("a click on the left half of a character puts the caret before it") {
	CHECK(NearestCaretStop(Wil(), 0) == 0);
	CHECK(NearestCaretStop(Wil(), 5) == 0);
}

TEST_CASE("a click on the right half of a character puts the caret after it") {
	CHECK(NearestCaretStop(Wil(), 7) == 1);
	CHECK(NearestCaretStop(Wil(), 11) == 1);
}

TEST_CASE("a click on the middle of a character puts the caret after it") {
	CHECK(NearestCaretStop(Wil(), 6) == 1);
}

TEST_CASE("a click on a stop puts the caret there") {
	CHECK(NearestCaretStop(Wil(), 12) == 1);
	CHECK(NearestCaretStop(Wil(), 15) == 2);
	CHECK(NearestCaretStop(Wil(), 18) == 3);
}

TEST_CASE("narrow characters are told apart") {
	CHECK(NearestCaretStop(Wil(), 13) == 1);
	CHECK(NearestCaretStop(Wil(), 14) == 2);
	CHECK(NearestCaretStop(Wil(), 16) == 2);
	CHECK(NearestCaretStop(Wil(), 17) == 3);
}

TEST_CASE("a click in the padding left of the text puts the caret at the start") {
	CHECK(NearestCaretStop(Wil(), -5) == 0);
}

TEST_CASE("a click past the end of the text puts the caret at the end") {
	CHECK(NearestCaretStop(Wil(), 200) == 3);
}

TEST_CASE("an empty box has only its start to click on") {
	CHECK(NearestCaretStop({ 0 }, 40) == 0);
	CHECK(NearestCaretStop({}, 40) == 0);
}

TEST_CASE("a character with no width does not stop the search short") {
	// A stop the same as the one before it, as a character the font has no
	// glyph for gives.
	std::vector<int> stops = { 0, 10, 10, 20 };
	CHECK(NearestCaretStop(stops, 19) == 3);
	CHECK(NearestCaretStop(stops, 12) == 2);
}
