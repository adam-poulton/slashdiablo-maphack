#include "doctest.h"
#include <vector>
#include "Drawing/ListDrag.h"

using namespace Drawing;

/*
 * A row carried over a list, without the game: rows are 14 pixels tall and start
 * 100 down the screen.
 */

namespace {
	unsigned int Gap(int middle, unsigned int first, unsigned int last) {
		return ListDrag::GapAt(middle, 100, 14, first, last);
	}
}

TEST_CASE("a carried row lands in the gap nearest the middle of it") {
	CHECK(Gap(100, 0, 5) == 0);
	CHECK(Gap(106, 0, 5) == 0);
	CHECK(Gap(107, 0, 5) == 1);
	CHECK(Gap(114 + 6, 0, 5) == 1);
	CHECK(Gap(100 + 3 * 14, 0, 5) == 3);
}

TEST_CASE("a row carried past either end lands at that end") {
	CHECK(Gap(20, 0, 5) == 0);
	CHECK(Gap(900, 0, 5) == 5);
	CHECK(Gap(107, 0, 0) == 0);
}

TEST_CASE("a row lands in a gap that is in view, however far the list is scrolled") {
	CHECK(Gap(100, 4, 9) == 4);
	CHECK(Gap(20, 4, 9) == 4);
	CHECK(Gap(100 + 14, 4, 9) == 5);
	CHECK(Gap(900, 4, 9) == 9);
}

TEST_CASE("a row in its own list is placed as if it had already left") {
	CHECK(ListDrag::PlaceIn(0, 2) == 0);
	CHECK(ListDrag::PlaceIn(1, 2) == 1);
	CHECK(ListDrag::PlaceIn(4, 2) == 3);
	CHECK(ListDrag::PlaceIn(5, 2) == 4);
}

TEST_CASE("the gaps either side of a row are the place it has") {
	CHECK(ListDrag::PlaceIn(2, 2) == 2);
	CHECK(ListDrag::PlaceIn(3, 2) == 2);
}

TEST_CASE("a row from another list is placed in the gap it is let go of in") {
	CHECK(ListDrag::PlaceIn(0, -1) == 0);
	CHECK(ListDrag::PlaceIn(3, -1) == 3);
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

TEST_CASE("a locked row stays where it is, and so does a group with one in it") {
	const std::vector<bool> movable(6, true);
	const std::vector<bool> locked = { false, false, true, false, false, false };
	CHECK(ListDrag::Landings(Rules(), movable, 2, locked).empty());
	CHECK(ListDrag::Landings(Rules(), movable, 0, locked).empty());
}

TEST_CASE("a row goes no further up than under the last locked row above it") {
	const std::vector<bool> movable(6, true);
	const std::vector<bool> locked = { false, true, false, false, false, false };
	CHECK(Plain(ListDrag::Landings(Rules(), movable, 5, locked)) == std::vector<std::vector<int>>{
		{ 0, 1, 2 }, { 0, 2, 3 }, { 3, 0, 4 }, { 4, 0, 5 }, { 4, 0, 6 } });
	CHECK(Plain(ListDrag::Landings(Rules(), movable, 4, locked)) == std::vector<std::vector<int>>{
		{ -1, 1, 3 }, { -1, 2, 4 }, { -1, 2, 6 } });
}

TEST_CASE("a row goes down past what is locked, and into no locked group") {
	const std::vector<bool> movable(6, true);
	const std::vector<bool> locked = { false, false, false, false, true, true };
	CHECK(Plain(ListDrag::Landings(Rules(), movable, 1, locked)) == std::vector<std::vector<int>>{
		{ 0, 0, 1 }, { 0, 0, 2 }, { 0, 1, 3 }, { 3, 0, 4 } });
	CHECK(Plain(ListDrag::Landings(Rules(), movable, 0, locked)) == std::vector<std::vector<int>>{
		{ -1, 0, 0 }, { -1, 0, 3 }, { -1, 1, 4 }, { -1, 2, 6 } });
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
