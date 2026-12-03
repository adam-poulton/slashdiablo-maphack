#include "doctest.h"
#include <string>
#include "ConfigText.h"

/*
 * A settings file with settings in it changed.
 *
 * The file is the player's: what has to hold is that a save changes the values
 * it was given and nothing else about it.
 */

using ConfigText::Apply;

TEST_CASE("A setting is changed where it stands, and the rest of the file is kept") {
	const std::string text =
		"// Slash Diablo settings\r\n"
		"\r\n"
		"Show Session:   True, None   // the window\r\n"
		"\tOpacity:\t40\r\n"
		"Other: a/b\r\n";
	CHECK(Apply(text, { { "Show Session", "False, VK_F2" }, { "Opacity", "55" } }) ==
		"// Slash Diablo settings\r\n"
		"\r\n"
		"Show Session:   False, VK_F2   // the window\r\n"
		"\tOpacity:\t55\r\n"
		"Other: a/b\r\n");
}

TEST_CASE("A value with a slash in it is replaced whole") {
	CHECK(Apply("Default Description: baal/chaos // shown in the lobby\r\n",
			{ { "Default Description", "cows" } }) ==
		"Default Description: cows // shown in the lobby\r\n");
}

TEST_CASE("A setting with no value yet is given one") {
	CHECK(Apply("Name: \r\n", { { "Name", "Baal" } }) == "Name: Baal\r\n");
	CHECK(Apply("Name:\r\n", { { "Name", "Baal" } }) == "Name: Baal\r\n");
}

TEST_CASE("A setting on no line is added at the end") {
	CHECK(Apply("One: 1\r\n", { { "Two", "2" } }) == "One: 1\r\nTwo: 2\r\n");
	CHECK(Apply("One: 1", { { "Two", "2" } }) == "One: 1\r\nTwo: 2");
	CHECK(Apply("// Two: 5\r\n", { { "Two", "2" } }) == "// Two: 5\r\nTwo: 2\r\n");
}

TEST_CASE("A setting given no value has its line taken out, and is not added") {
	CHECK(Apply("One: 1\r\nTwo: 2\r\nThree: 3\r\n", { { "Two", "" } }) ==
		"One: 1\r\nThree: 3\r\n");
	CHECK(Apply("One: 1\r\n", { { "Two", "" } }) == "One: 1\r\n");
}

TEST_CASE("Only the first of several lines setting one key is changed") {
	CHECK(Apply("One: 1\r\nOne: 2\r\n", { { "One", "3" } }) == "One: 3\r\nOne: 2\r\n");
}

TEST_CASE("A line of any length is kept whole") {
	const std::string longLine = "Long: " + std::string(5000, 'x');
	CHECK(Apply(longLine + "\r\nOne: 1\r\n", { { "One", "2" } }) ==
		longLine + "\r\nOne: 2\r\n");
}
