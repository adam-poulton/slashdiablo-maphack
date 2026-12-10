#include "doctest.h"
#include <string>
#include <vector>
#include "Drawing/Organisms/Tablehook/TableRows.h"

/*
 * The arithmetic under a table: what a click on a heading makes of the order,
 * how a column's cells are put in order, and which rows are on screen where
 * each is as tall as what is in it.
 */

using namespace Drawing::TableRows;

namespace {

std::vector<unsigned int> Rows(std::initializer_list<unsigned int> rows) {
	return std::vector<unsigned int>(rows);
}

}  // namespace

TEST_CASE("a heading clicked sorts upwards, then downwards, then not at all") {
	Sort sort;
	CHECK(sort.column == -1);

	sort = Next(sort, 2);
	CHECK(sort == Sort(2, false));
	sort = Next(sort, 2);
	CHECK(sort == Sort(2, true));
	sort = Next(sort, 2);
	CHECK(sort == Sort());

	SUBCASE("another heading starts upwards, whichever way the last one went") {
		CHECK(Next(Sort(2, true), 0) == Sort(0, false));
	}
}

TEST_CASE("a column of words is sorted whatever their case") {
	std::vector<Key> keys = { Key("pear"), Key("Apple"), Key("fig"), Key("apple pie") };
	CHECK(Ordered(keys, false) == Rows({ 1, 3, 2, 0 }));
	CHECK(Ordered(keys, true) == Rows({ 0, 2, 3, 1 }));
}

TEST_CASE("a column of numbers is sorted by their size, not their spelling") {
	std::vector<Key> keys = { Key("10", 10), Key("9", 9), Key("1-7", 1), Key("100", 100) };
	CHECK(Ordered(keys, false) == Rows({ 2, 1, 0, 3 }));
	CHECK(Ordered(keys, true) == Rows({ 3, 0, 1, 2 }));

	SUBCASE("a number is ahead of a word") {
		std::vector<Key> mixed = { Key("none"), Key("5", 5) };
		CHECK(Ordered(mixed, false) == Rows({ 1, 0 }));
	}
}

TEST_CASE("rows a column cannot tell apart keep the order they were given in") {
	std::vector<Key> keys = { Key("b"), Key("a"), Key("b"), Key("a") };
	CHECK(Ordered(keys, false) == Rows({ 1, 3, 0, 2 }));
	CHECK(Ordered(keys, true) == Rows({ 0, 2, 1, 3 }));
}

TEST_CASE("an empty cell is last whichever way its column is sorted") {
	std::vector<Key> keys = { Key(), Key("b"), Key(""), Key("a") };
	CHECK(Ordered(keys, false) == Rows({ 3, 1, 0, 2 }));
	CHECK(Ordered(keys, true) == Rows({ 1, 3, 0, 2 }));

	SUBCASE("a cell that says a number is not empty for having no words") {
		std::vector<Key> ticks = { Key("", 1), Key("Yes", 0), Key("", 1) };
		CHECK(Ordered(ticks, false) == Rows({ 1, 0, 2 }));
		CHECK(Ordered(ticks, true) == Rows({ 0, 2, 1 }));
	}
}

TEST_CASE("only the rows that are whole are shown") {
	const std::vector<unsigned int> heights = { 17, 29, 17, 41, 17 };

	CHECK(Fitting(heights, 0, 63) == 3);
	CHECK(Fitting(heights, 0, 62) == 2);
	CHECK(Fitting(heights, 3, 100) == 2);
	CHECK(Fitting(heights, 5, 100) == 0);

	SUBCASE("a row taller than the room is still reached") {
		CHECK(Fitting(heights, 3, 20) == 1);
	}

	SUBCASE("no rows show none") {
		CHECK(Fitting(std::vector<unsigned int>(), 0, 100) == 0);
	}
}

TEST_CASE("scrolling stops with the last row whole at the foot") {
	const std::vector<unsigned int> heights = { 17, 29, 17, 41, 17 };

	// The last two come to 58 and the last three to 75.
	CHECK(LastStart(heights, 58) == 3);
	CHECK(LastStart(heights, 74) == 3);
	CHECK(LastStart(heights, 75) == 2);

	SUBCASE("rows that all fit are not scrolled") {
		CHECK(LastStart(heights, 121) == 0);
		CHECK(LastStart(std::vector<unsigned int>(), 50) == 0);
	}

	SUBCASE("a last row taller than the room is where scrolling ends") {
		CHECK(LastStart(heights, 10) == 4);
	}
}

TEST_CASE("a section starts wherever what the rows are under changes") {
	const std::vector<Section> sections = Runs({ "Axe", "Axe", "Bow", "Axe", "Axe" });
	REQUIRE(sections.size() == 3);
	CHECK(sections[0].label == "Axe");
	CHECK(sections[0].first == 0);
	CHECK(sections[1].label == "Bow");
	CHECK(sections[1].first == 2);
	CHECK(sections[2].first == 3);

	CHECK(CountIn(sections, 0, 5) == 2);
	CHECK(CountIn(sections, 1, 5) == 1);
	CHECK(CountIn(sections, 2, 5) == 2);
	CHECK(CountIn(sections, 3, 5) == 0);

	SUBCASE("no rows are in no sections") {
		CHECK(Runs({}).empty());
	}
}

TEST_CASE("rows are gathered under what they say, in the order asked for") {
	const std::vector<std::string> labels = { "Bow", "Axe", "Ring", "Bow", "Amulet", "Axe" };

	CHECK(Gathered(labels, { "Axe", "Bow" }) == Rows({ 1, 5, 0, 3, 4, 2 }));

	SUBCASE("what the order leaves out is by name, whatever its case") {
		CHECK(Gathered({ "ring", "Amulet", "Ring" }, {}) == Rows({ 1, 0, 2 }));
	}
}

TEST_CASE("a table's lines are its headings with their rows under them") {
	const std::vector<Section> sections = { Section("One", 0), Section("Two", 2) };
	const std::vector<unsigned int> asGiven = { 0, 1, 2, 3, 4 };

	std::vector<Line> lines = Lines(sections, {}, asGiven);
	CHECK(lines == std::vector<Line>({ Line(0, -1), Line(0, 0), Line(0, 1), Line(1, -1), Line(1, 2),
		Line(1, 3), Line(1, 4) }));
	CHECK(lines[0].IsHeading());
	CHECK(lines[1].IsRow());

	SUBCASE("a folded section keeps its heading and none of its rows") {
		lines = Lines(sections, { true, false }, asGiven);
		CHECK(lines == std::vector<Line>({ Line(0, -1), Line(1, -1), Line(1, 2), Line(1, 3),
			Line(1, 4) }));
		CHECK(PlaceOf(lines, Line(1, 3)) == 3);
		CHECK(PlaceOf(lines, Line(0, 1)) == -1);
	}

	SUBCASE("sorting orders the rows of each section and leaves the sections where they were") {
		lines = Lines(sections, {}, { 4, 1, 3, 0, 2 });
		CHECK(lines == std::vector<Line>({ Line(0, -1), Line(0, 1), Line(0, 0), Line(1, -1),
			Line(1, 4), Line(1, 3), Line(1, 2) }));
	}

	SUBCASE("rows ahead of the first section are under no heading") {
		lines = Lines({ Section("Late", 2) }, {}, { 0, 1, 2 });
		CHECK(lines == std::vector<Line>({ Line(-1, 0), Line(-1, 1), Line(0, -1), Line(0, 2) }));
	}

	SUBCASE("a table with no sections is its rows") {
		lines = Lines({}, {}, { 2, 0, 1 });
		CHECK(lines == std::vector<Line>({ Line(-1, 2), Line(-1, 0), Line(-1, 1) }));
	}
}

TEST_CASE("a row is brought on screen by moving the view as little as it takes") {
	const std::vector<unsigned int> heights = { 17, 29, 17, 41, 17 };

	CHECK(Reveal(heights, 2, 60, 0) == 0);
	CHECK(Reveal(heights, 0, 63, 2) == 0);
	// The first three come to 63, so the fourth is whole only from the third.
	CHECK(Reveal(heights, 0, 63, 3) == 2);
	CHECK(Reveal(heights, 0, 63, 4) == 3);

	SUBCASE("a row taller than the room is shown from its top") {
		CHECK(Reveal(heights, 0, 20, 3) == 3);
	}

	SUBCASE("a row that is not there moves nothing") {
		CHECK(Reveal(heights, 1, 63, 9) == 1);
	}
}

TEST_CASE("a point is on the row whose height it falls in") {
	const std::vector<unsigned int> heights = { 17, 29, 17, 41, 17 };

	CHECK(At(heights, 1, 3, 0) == 1);
	CHECK(At(heights, 1, 3, 28) == 1);
	CHECK(At(heights, 1, 3, 29) == 2);
	CHECK(At(heights, 1, 3, 46) == 3);

	SUBCASE("and on none past the last shown, or above the first") {
		CHECK(At(heights, 1, 2, 46) == -1);
		CHECK(At(heights, 1, 3, 87) == -1);
		CHECK(At(heights, 1, 3, -1) == -1);
	}
}
