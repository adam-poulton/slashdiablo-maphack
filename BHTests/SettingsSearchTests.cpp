#include "doctest.h"
#include <string>
#include <vector>
#include "Modules/Settings/SettingsSearch.h"

/*
 * Which settings a search in the settings window finds.
 */

using namespace Settings;

typedef std::vector<std::string> Strings;

static bool Finds(const std::string& query, const Search::Fields& fields) {
	return Search::Matches(Search::Words(query), fields);
}

static Search::Fields Border() {
	Search::Fields fields;
	fields.own = "border color race hud border color";
	fields.place = "race hud";
	fields.about = "the color of the line round the panel behind the text.";
	return fields;
}

TEST_CASE("a query is its words, in lower case") {
	CHECK(Search::Words("") == Strings{});
	CHECK(Search::Words("   ") == Strings{});
	CHECK(Search::Words("  Border   Color ") == Strings{ "border", "color" });
	CHECK(Search::Words("Rule's\tmap") == Strings{ "rule's", "map" });
}

TEST_CASE("a setting is found anywhere in its own words") {
	CHECK(Finds("border color", Border()));
	CHECK(Finds("col", Border()));
	CHECK(Finds("order", Border()));
}

TEST_CASE("every word of a query is found, in any order and any field") {
	CHECK(Finds("color border", Border()));
	CHECK(Finds("race line", Border()));
	CHECK_FALSE(Finds("border session", Border()));
}

TEST_CASE("where a setting is and what it does are found by the start of a word") {
	Search::Fields fields;
	fields.own = "show chests";
	fields.place = "automap chests and shrines";
	fields.about = "marks every chest on the map.";
	CHECK(Finds("shrines", fields));
	CHECK(Finds("shr", fields));
	CHECK_FALSE(Finds("rines", fields));
	CHECK(Finds("marks", fields));
	CHECK_FALSE(Finds("arks", fields));
	CHECK(Finds("automap chest", fields));
}

TEST_CASE("a row with nothing to be found by is never found, and no words find nothing") {
	CHECK_FALSE(Finds("border", Search::Fields()));
	CHECK_FALSE(Finds("", Border()));
	CHECK_FALSE(Finds("  ", Border()));
}
