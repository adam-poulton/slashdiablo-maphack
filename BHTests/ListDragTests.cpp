#include "doctest.h"
#include <vector>
#include "Drawing/ListDrag.h"

using namespace Drawing;

/*
 * A row carried over a list, without the game: rows are 14 pixels tall and start
 * 100 down the screen.
 */

namespace {
	unsigned int Place(int middle, unsigned int first, unsigned int rows) {
		return ListDrag::PlaceAt(middle, 100, 14, first, rows);
	}
}

TEST_CASE("a carried row lands where the middle of it is") {
	CHECK(Place(107, 0, 5) == 0);
	CHECK(Place(113, 0, 5) == 0);
	CHECK(Place(114, 0, 5) == 1);
	CHECK(Place(107 + 3 * 14, 0, 5) == 3);
}

TEST_CASE("a row carried past either end lands at that end") {
	CHECK(Place(20, 0, 5) == 0);
	CHECK(Place(900, 0, 5) == 5);
	CHECK(Place(107, 0, 0) == 0);
}

TEST_CASE("a place is counted from the top of the list, however far it is scrolled") {
	CHECK(Place(107, 4, 20) == 4);
	CHECK(Place(90, 4, 20) == 4);
	CHECK(Place(107 + 14, 4, 20) == 5);
}

TEST_CASE("a row picked up and not moved is over the place it left") {
	// The third of five, of which there are four beside it.
	CHECK(Place(107 + 2 * 14, 0, 4) == 2);
	CHECK(ListDrag::Order(5, 2, 2) == std::vector<int>{ 0, 1, ListDrag::Slot, 3, 4 });
}

TEST_CASE("the rows close up over the one carried and open where it would land") {
	CHECK(ListDrag::Order(4, 0, 3) == std::vector<int>{ 1, 2, 3, ListDrag::Slot });
	CHECK(ListDrag::Order(4, 3, 0) == std::vector<int>{ ListDrag::Slot, 0, 1, 2 });
}

TEST_CASE("a list a row is carried into is a row longer") {
	CHECK(ListDrag::Order(2, -1, 1) == std::vector<int>{ 0, ListDrag::Slot, 1 });
	CHECK(ListDrag::Order(0, -1, 0) == std::vector<int>{ ListDrag::Slot });
	CHECK(ListDrag::Order(2, -1, 9) == std::vector<int>{ 0, 1, ListDrag::Slot });
}

TEST_CASE("a list with nothing carried over it is drawn as it is") {
	CHECK(ListDrag::Order(3, -1, -1) == std::vector<int>{ 0, 1, 2 });
}

namespace {
	using ListTree::Node;

	// 0 Uniques   group
	// 1   Ring
	// 2   Amulet
	// 3 Empty     group
	// 4 Runes     group
	// 5   High
	std::vector<Node> Rules() {
		return { Node(0, true), Node(1), Node(1), Node(0, true), Node(0, true), Node(1) };
	}

	std::vector<ListDrag::Landing> LandingsOf(const std::vector<Node>& nodes, unsigned int row) {
		return ListDrag::Landings(nodes, std::vector<bool>(nodes.size(), true), row);
	}

	std::vector<std::vector<int>> Plain(const std::vector<ListDrag::Landing>& landings) {
		std::vector<std::vector<int>> plain;
		for (const ListDrag::Landing& each : landings)
			plain.push_back({ each.parent, (int)each.at, (int)each.before });
		return plain;
	}
}

TEST_CASE("a row in a group can be put anywhere in any group, an empty one too") {
	CHECK(Plain(LandingsOf(Rules(), 1)) == std::vector<std::vector<int>>{
		{ 0, 0, 1 }, { 0, 0, 2 }, { 0, 1, 3 }, { 3, 0, 4 }, { 4, 0, 5 }, { 4, 1, 6 } });
}

TEST_CASE("a group can be put among the groups, and not in one") {
	CHECK(Plain(LandingsOf(Rules(), 3)) == std::vector<std::vector<int>>{
		{ -1, 0, 0 }, { -1, 1, 3 }, { -1, 1, 4 }, { -1, 2, 6 } });
}

TEST_CASE("a row keeps to the rows beside it that can be moved") {
	// A caption and a row that stays, then a caption over three that move.
	const std::vector<Node> nodes(6);
	const std::vector<bool> movable = { false, false, false, true, true, true };
	CHECK(Plain(ListDrag::Landings(nodes, movable, 4)) == std::vector<std::vector<int>>{
		{ -1, 0, 3 }, { -1, 1, 4 }, { -1, 1, 5 }, { -1, 2, 6 } });
}

TEST_CASE("a row stepped past the end of its group goes into the next") {
	const std::vector<ListDrag::Landing> landings = LandingsOf(Rules(), 2);
	const int down = ListDrag::Beside(landings, 2, 1), up = ListDrag::Beside(landings, 2, -1);
	REQUIRE(down >= 0);
	REQUIRE(up >= 0);
	CHECK(landings[down].parent == 3);
	CHECK(landings[down].at == 0);
	CHECK(landings[up].parent == 0);
	CHECK(landings[up].at == 0);
}

TEST_CASE("a row at either end has nowhere further to be stepped") {
	CHECK(ListDrag::Beside(LandingsOf(Rules(), 1), 1, -1) == -1);
	CHECK(ListDrag::Beside(LandingsOf(Rules(), 5), 5, 1) == -1);
	CHECK(ListDrag::Beside(LandingsOf(Rules(), 4), 4, 1) == -1);
}

TEST_CASE("moving one of some things leaves the rest in their order") {
	std::vector<int> things = { 0, 1, 2, 3, 4 };
	ListDrag::Move(things, 1, 3);
	CHECK(things == std::vector<int>{ 0, 2, 3, 1, 4 });
	ListDrag::Move(things, 3, 1);
	CHECK(things == std::vector<int>{ 0, 1, 2, 3, 4 });
	ListDrag::Move(things, 2, 2);
	ListDrag::Move(things, 5, 0);
	ListDrag::Move(things, 0, 5);
	CHECK(things == std::vector<int>{ 0, 1, 2, 3, 4 });
}
