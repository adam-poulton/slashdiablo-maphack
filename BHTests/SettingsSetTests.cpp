#include "doctest.h"
#include <string>
#include <vector>
#include "Modules/Settings/SettingsSet.h"

/*
 * A setting that is any number of a list of options, kept as a line of text
 * naming the values of the ones chosen.
 */

using namespace Settings;

typedef std::vector<unsigned int> Numbers;

TEST_CASE("a line names its values in order") {
	CHECK(Set::Read("107, 131") == Numbers{ 107, 131 });
	CHECK(Set::Read("131,8") == Numbers{ 131, 8 });
}

TEST_CASE("an empty line names nothing") {
	CHECK(Set::Read("").empty());
	CHECK(Set::Read("  ").empty());
}

TEST_CASE("what is not a number is passed over, and a value named twice counts once") {
	CHECK(Set::Read("107; x, 131 107") == Numbers{ 107, 131 });
}

TEST_CASE("a line written is read back as it was") {
	const Numbers values = { 8, 107, 131 };
	CHECK(Set::Write(values) == "8, 107, 131");
	CHECK(Set::Read(Set::Write(values)) == values);
	CHECK(Set::Write(Numbers()) == "");
}

TEST_CASE("the options chosen are those whose values the line names, by their places") {
	const Numbers options = { 1, 8, 107, 131 };
	CHECK(Set::Chosen("131, 8", options) == Numbers{ 1, 3 });
	CHECK(Set::Chosen("", options).empty());
}

TEST_CASE("a value no option has chooses nothing") {
	CHECK(Set::Chosen("55, 107", Numbers{ 8, 107 }) == Numbers{ 1 });
	CHECK(Set::Chosen("107", Numbers()).empty());
}

TEST_CASE("choosing writes the values in the order of the options") {
	const Numbers options = { 1, 8, 107, 131 };
	CHECK(Set::Choose("", Numbers{ 3, 1 }, options) == "8, 131");
	CHECK(Set::Choose("8, 131", Numbers(), options) == "");
}

TEST_CASE("choosing keeps the values of the line that no option has") {
	CHECK(Set::Choose("55, 107", Numbers{ 0 }, Numbers{ 8, 107 }) == "8, 55");
	CHECK(Set::Choose("107, 131", Numbers(), Numbers()) == "107, 131");
}
