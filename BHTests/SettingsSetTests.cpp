#include "doctest.h"
#include <string>
#include <vector>
#include "Modules/Settings/SettingsSet.h"

/*
 * A setting that is any number of a list of options, kept as a line of text
 * naming the values of the ones chosen.
 */

using namespace Settings;

typedef std::vector<unsigned int> Places;
typedef std::vector<std::string> Words;

TEST_CASE("a line names its values in order") {
	CHECK(Set::Read("107, 131") == Words{ "107", "131" });
	CHECK(Set::Read("rin,amu cap") == Words{ "rin", "amu", "cap" });
}

TEST_CASE("an empty line names nothing") {
	CHECK(Set::Read("").empty());
	CHECK(Set::Read(" , ,").empty());
}

TEST_CASE("a value is read in lower case, and one named twice counts once") {
	CHECK(Set::Read(" CI0 ,cap,, rin  ci0,Cap ") == Words{ "ci0", "cap", "rin" });
}

TEST_CASE("a line of numbers passes over what is not one") {
	CHECK(Set::ReadNumbers("107, x, 131 107") == Places{ 107, 131 });
	CHECK(Set::ReadNumbers("12a, -4, 99999999999, 8") == Places{ 8 });
}

TEST_CASE("a line written is read back as it was") {
	const Words values = { "ci0", "cap", "107" };
	CHECK(Set::Write(values) == "ci0, cap, 107");
	CHECK(Set::Read(Set::Write(values)) == values);
	CHECK(Set::Write(Words()) == "");
}

TEST_CASE("the options chosen are those whose values the line names, by their places") {
	const Words options = { "1", "8", "107", "131" };
	CHECK(Set::Chosen("131, 8", options) == Places{ 1, 3 });
	CHECK(Set::Chosen("", options).empty());
}

TEST_CASE("a value no option has chooses nothing") {
	CHECK(Set::Chosen("55, 107", Words{ "8", "107" }) == Places{ 1 });
	CHECK(Set::Chosen("107", Words()).empty());
}

TEST_CASE("choosing writes the values in the order of the options") {
	const Words options = { "amu", "cap", "rin", "uap" };
	CHECK(Set::Choose("", Places{ 3, 1 }, options) == "cap, uap");
	CHECK(Set::Choose("cap, uap", Places(), options) == "");
}

TEST_CASE("choosing keeps the values of the line that no option has") {
	CHECK(Set::Choose("zzz, cap", Places{ 0 }, Words{ "amu", "cap" }) == "amu, zzz");
	CHECK(Set::Choose("107, 131", Places(), Words()) == "107, 131");
}
