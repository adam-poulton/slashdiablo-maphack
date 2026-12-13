#include "doctest.h"
#include <string>
#include <vector>
#include "Modules/Forge/GroundLines.h"

/*
 * A label as the game stacks it on the ground: the first line lowest, and a
 * colour running on into the lines after the one that sets it.
 */

typedef std::vector<std::string> Lines;

TEST_CASE("a label of one line is that line") {
	CHECK(GroundLines::Stack("Ring") == Lines{ "Ring" });
	CHECK(GroundLines::Stack("") == Lines{ "" });
}

TEST_CASE("a label's first line is at the bottom") {
	CHECK(GroundLines::Stack("Alpha\nBeta\nGamma") == Lines{ "Gamma", "Beta", "Alpha" });
}

TEST_CASE("a colour runs on into the next line") {
	CHECK(GroundLines::Stack("\377c1Alpha\nBeta") == Lines{ "\377c1Beta", "\377c1Alpha" });
}

TEST_CASE("the colour a line ends in is the one that runs on") {
	CHECK(GroundLines::Stack("\377c1Al\377c4pha\nBeta\nGamma") ==
		Lines{ "\377c4Gamma", "\377c4Beta", "\377c1Al\377c4pha" });
	CHECK(GroundLines::Stack("\377c1Alpha\n\377c8Beta\nGamma") ==
		Lines{ "\377c8Gamma", "\377c1\377c8Beta", "\377c1Alpha" });
}

TEST_CASE("a colour code cut off at a line's end names no colour") {
	CHECK(GroundLines::Stack("Alpha\377c\nBeta") == Lines{ "Beta", "Alpha\377c" });
}

TEST_CASE("an empty line keeps its place") {
	CHECK(GroundLines::Stack("Alpha\n\nGamma") == Lines{ "Gamma", "", "Alpha" });
}
