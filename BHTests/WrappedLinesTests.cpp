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

TEST_CASE("a line break ends the line it is on") {
	CHECK(Wrapped("WW\nWW", 100) == Words{ "WW\n", "WW" });
	CHECK(Wrapped("WW\n\nW", 100) == Words{ "WW\n", "\n", "W" });
	CHECK(Wrapped("\n", 100) == Words{ "\n", "" });
	// Text that ends in a break has an empty line after it, for the caret.
	CHECK(Wrapped("WW\n", 100) == Words{ "WW\n", "" });
	// A break is never measured: "WW WW" fills the room exactly.
	CHECK(Wrapped("WW WW\nW", 42) == Words{ "WW WW\n", "W" });
	CHECK(Wrapped("WW WW WW\nW", 42) == Words{ "WW WW ", "WW\n", "W" });
	// Spaces before a break hang past the room, and the break stays with them.
	CHECK(Wrapped("WW  \nW", 21) == Words{ "WW  \n", "W" });
}

TEST_CASE("every character of lines is on one line, whatever the room") {
	const std::string text = "ItemDisplay[rin]: %NAME%\n\n  // Runes\nItemDisplay[r33]: WWWWWWWWWW\n";
	for (unsigned int room = 0; room < 400; room += 7) {
		const std::vector<TextLine> lines = Lines(text, room);
		unsigned int at = 0;
		for (size_t i = 0; i < lines.size(); i++) {
			CHECK(lines[i].from == at);
			CHECK((lines[i].length > 0 || i + 1 == lines.size()));
			at = lines[i].End();
		}
		CHECK(at == text.size());
		CHECK(lines.back().length == 0);
	}
}

TEST_CASE("a caret on a line that breaks stops before the break") {
	const std::vector<TextLine> lines = Lines("WW\nWW", 100);
	REQUIRE(lines.size() == 2);
	CHECK(LastStop(lines, 0) == 2);
	CHECK(LineOf(lines, 2) == 0);
	CHECK(LineOf(lines, 3) == 1);
	CHECK(LastStop(lines, 1) == 5);
}

TEST_CASE("what is pasted into a box of lines keeps its breaks") {
	CHECK(PastedLines("a\r\nb\rc\nd") == "a\nb\nc\nd");
	CHECK(PastedLines("\r\n\r\n") == "\n\n");
	CHECK(PastedLines("a\tb\x01\x7F") == "a b");
	CHECK(PastedLines("") == "");
	CHECK(CopiedLines("a\nb\n") == "a\r\nb\r\n");
	CHECK(PastedLines(CopiedLines("one\n\ntwo")) == "one\n\ntwo");
}
