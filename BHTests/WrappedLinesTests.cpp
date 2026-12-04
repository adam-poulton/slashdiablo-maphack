#include "doctest.h"
#include <string>
#include <vector>
#include "Drawing/Molecules/Inputhook/PastedText.h"
#include "Drawing/Molecules/Inputhook/WrappedLines.h"

/*
 * How a text box that wraps breaks its text into lines, and what it takes of
 * text pasted into it.
 *
 * Measured in a font where an 'i' is 3 pixels wide, a space 2, and anything else
 * 10, so that a count of characters is never the answer.
 */

using namespace Drawing;

static std::vector<TextLine> Lines(const std::string& text, unsigned int room) {
	return WrapLines(text, room, [&text](unsigned int from, unsigned int length) {
		REQUIRE(from + length <= text.size());
		unsigned int width = 0;
		for (unsigned int i = from; i < from + length; i++)
			width += text[i] == 'i' ? 3 : (text[i] == ' ' ? 2 : 10);
		return width;
	});
}

static std::vector<std::string> Wrapped(const std::string& text, unsigned int room) {
	std::vector<std::string> words;
	for (const TextLine& line : Lines(text, room))
		words.push_back(text.substr(line.from, line.length));
	return words;
}

typedef std::vector<std::string> Words;

TEST_CASE("text that fits is one line, and so is none at all") {
	CHECK(Wrapped("WW WW", 42) == Words{ "WW WW" });
	CHECK(Wrapped("", 42) == Words{ "" });
}

TEST_CASE("a line breaks after a space, which stays on the line it ends") {
	CHECK(Wrapped("WW WW WW", 42) == Words{ "WW WW ", "WW" });
	CHECK(Wrapped("WW WWW", 42) == Words{ "WW ", "WWW" });
	// The spaces hang past the room rather than start the next line.
	CHECK(Wrapped("WWWW    W", 41) == Words{ "WWWW    ", "W" });
}

TEST_CASE("a word wider than the room is broken where it stops fitting") {
	CHECK(Wrapped("WWWWWW", 40) == Words{ "WWWW", "WW" });
	CHECK(Wrapped("W WWWWWW", 40) == Words{ "W ", "WWWW", "WW" });
	CHECK(Wrapped("iiiiiiiiiiiiW", 30) == Words{ "iiiiiiiiii", "iiW" });
}

TEST_CASE("room for less than a character still gets through the text") {
	CHECK(Wrapped("WWW", 5) == Words{ "W", "W", "W" });
	CHECK(Wrapped("WW", 0) == Words{ "W", "W" });
}

TEST_CASE("every character is on one line, whatever the room") {
	const std::string text = "ItemDisplay[NMAG !RW (RUNE=0)]:  %WHITE%%NAME% iiiii   WWWWWWWWWWWWWWW ";
	for (unsigned int room = 0; room < 400; room += 7) {
		unsigned int at = 0;
		for (const TextLine& line : Lines(text, room)) {
			CHECK(line.from == at);
			CHECK(line.length > 0);
			at = line.End();
		}
		CHECK(at == text.size());
	}
}

TEST_CASE("what is pasted comes in as one line") {
	CHECK(PastedText("ItemDisplay[rin]: %NAME%\r\n") == "ItemDisplay[rin]: %NAME%");
	CHECK(PastedText("\r\n\tone\r\n\r\ntwo") == "one two");
	CHECK(PastedText("a  b ") == "a  b ");
	CHECK(PastedText("a\x01\x7F" "b\xE9") == "ab\xE9");
	CHECK(PastedText("") == "");
}

TEST_CASE("a caret between two lines is at the start of the second") {
	const std::vector<TextLine> lines = Lines("WW WW WW", 42);
	REQUIRE(lines.size() == 2);
	CHECK(LineOf(lines, 0) == 0);
	CHECK(LineOf(lines, 5) == 0);
	CHECK(LineOf(lines, 6) == 1);
	CHECK(LineOf(lines, 8) == 1);
	CHECK(LastStop(lines, 0) == 5);
	CHECK(LastStop(lines, 1) == 8);
	CHECK(LastStop(Lines("", 42), 0) == 0);
}
