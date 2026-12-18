#include "doctest.h"
#include <random>
#include <vector>
#include "../BH/Drawing/ListTree.h"

/*
 * Which rows of a list that nests are shown, folded and searched.
 */

using namespace Drawing::ListTree;

namespace {
	// 0 Act 1            group
	// 1   Cold Plains    group
	// 2     Bishibosh
	// 3     Corpsefire
	// 4   Countess
	// 5 Act 2            group
	// 6   Radament
	// 7 Loose
	std::vector<Node> Acts() {
		return { Node(0, true), Node(1, true), Node(2), Node(2), Node(1), Node(0, true),
			Node(1), Node(0) };
	}

	std::vector<bool> Only(std::vector<unsigned int> rows) {
		std::vector<bool> flags(Acts().size(), false);
		for (unsigned int row : rows)
			flags[row] = true;
		return flags;
	}
}

TEST_CASE("A group holds every deeper row after it, and anything else holds nothing") {
	std::vector<Node> nodes = Acts();
	CHECK(End(nodes, 0) == 5);
	CHECK(End(nodes, 1) == 4);
	CHECK(End(nodes, 5) == 7);
	CHECK(End(nodes, 2) == 3);
	CHECK(End(nodes, 7) == 8);
}

TEST_CASE("A row's parent is the group it is directly under") {
	std::vector<Node> nodes = Acts();
	CHECK(Parent(nodes, 0) == -1);
	CHECK(Parent(nodes, 1) == 0);
	CHECK(Parent(nodes, 3) == 1);
	CHECK(Parent(nodes, 4) == 0);
	CHECK(Parent(nodes, 6) == 5);
	CHECK(Parent(nodes, 7) == -1);
}

TEST_CASE("A row deeper than a row that is no group has no parent") {
	std::vector<Node> nodes = { Node(0), Node(1) };
	CHECK(Parent(nodes, 1) == -1);
}

TEST_CASE("A folded group counts the rows it hides, at every depth, but not its groups") {
	std::vector<Node> nodes = Acts();
	CHECK(CountUnder(nodes, 0) == 3);
	CHECK(CountUnder(nodes, 1) == 2);
	CHECK(CountUnder(nodes, 5) == 1);
	CHECK(CountUnder(nodes, 2) == 0);
}

TEST_CASE("A folded group in a narrowed list counts only the rows that are left") {
	std::vector<Node> nodes = Acts();
	const std::vector<bool> keep = Matching(nodes, Only({ 3 }));
	CHECK(CountUnder(nodes, 0, keep) == 1);
	CHECK(CountUnder(nodes, 1, keep) == 1);
	CHECK(CountUnder(nodes, 5, keep) == 0);
}

TEST_CASE("A row kept besides what was found comes with its groups and nothing else") {
	std::vector<Node> nodes = Acts();
	std::vector<bool> keep = Matching(nodes, Only({ 7 }));
	Keep(nodes, keep, 3);
	CHECK(Shown(nodes, std::vector<bool>(), keep) == std::vector<unsigned int>({ 0, 1, 3, 7 }));
	keep = Matching(nodes, Only({}));
	Keep(nodes, keep, 1);
	CHECK(Shown(nodes, std::vector<bool>(), keep) == std::vector<unsigned int>({ 0, 1 }));
}

TEST_CASE("A row taken out gives way to the one after it in its group, then before it, then the group") {
	std::vector<Node> nodes = Acts();
	const std::vector<unsigned int> all = Shown(nodes, std::vector<bool>());
	CHECK(Neighbour(nodes, all, 2) == 3);
	CHECK(Neighbour(nodes, all, 3) == 2);
	CHECK(Neighbour(nodes, all, 6) == 5);
	CHECK(Neighbour(nodes, all, 0) == 5);
	CHECK(Neighbour(nodes, all, 7) == 5);
}

TEST_CASE("A row taken out never gives way to one that is not shown") {
	std::vector<Node> nodes = { Node(0, true), Node(1), Node(1), Node(1), Node(0, true) };
	CHECK(Neighbour(nodes, { 0, 1, 3 }, 1) == 3);
	CHECK(Neighbour(nodes, { 0, 1 }, 1) == 0);
	CHECK(Neighbour(nodes, { 0 }, 0) == -1);
}

TEST_CASE("With nothing folded every row is shown") {
	std::vector<unsigned int> shown = Shown(Acts(), std::vector<bool>());
	CHECK(shown == std::vector<unsigned int>({ 0, 1, 2, 3, 4, 5, 6, 7 }));
}

TEST_CASE("A folded group is shown without what is under it") {
	CHECK(Shown(Acts(), Only({ 1 })) == std::vector<unsigned int>({ 0, 1, 4, 5, 6, 7 }));
	CHECK(Shown(Acts(), Only({ 0 })) == std::vector<unsigned int>({ 0, 5, 6, 7 }));
}

TEST_CASE("A group folded inside a folded one stays folded once the outer opens") {
	std::vector<bool> folded = Only({ 0, 1 });
	CHECK(Shown(Acts(), folded) == std::vector<unsigned int>({ 0, 5, 6, 7 }));
	folded[0] = false;
	CHECK(Shown(Acts(), folded) == std::vector<unsigned int>({ 0, 1, 4, 5, 6, 7 }));
}

TEST_CASE("Folding a row that is no group hides nothing") {
	CHECK(Shown(Acts(), Only({ 2 })).size() == 8);
}

TEST_CASE("A search keeps what it found, with the groups it is in") {
	std::vector<bool> keep = Matching(Acts(), Only({ 3 }));
	CHECK(Shown(Acts(), std::vector<bool>(), keep) == std::vector<unsigned int>({ 0, 1, 3 }));
}

TEST_CASE("A group found by a search keeps everything under it") {
	std::vector<bool> keep = Matching(Acts(), Only({ 1 }));
	CHECK(Shown(Acts(), std::vector<bool>(), keep) == std::vector<unsigned int>({ 0, 1, 2, 3 }));
}

TEST_CASE("A search that finds nothing keeps nothing") {
	std::vector<bool> keep = Matching(Acts(), Only({}));
	CHECK(Shown(Acts(), std::vector<bool>(), keep).empty());
}

TEST_CASE("A row under no group is found on its own") {
	std::vector<bool> keep = Matching(Acts(), Only({ 7 }));
	CHECK(Shown(Acts(), std::vector<bool>(), keep) == std::vector<unsigned int>({ 7 }));
}

TEST_CASE("A search is matched without its case or the spaces round it") {
	CHECK(Needle("  Zod Rune ") == "zod rune");
	CHECK(Needle("   ").empty());
	CHECK(Finds("Zod Rune - hidden", Needle("ZOD")));
	CHECK(Finds("Zod Rune", Needle("d r")));
	CHECK_FALSE(Finds("Amulet", Needle("ring")));
	CHECK(Finds("Amulet", Needle("")));
}

TEST_CASE("A search keeps what it says it does, however the rows nest") {
	std::mt19937 random(7);
	for (int round = 0; round < 2000; round++) {
		std::vector<Node> nodes;
		std::vector<bool> found, expected;
		const unsigned int count = random() % 14;
		for (unsigned int i = 0; i < count; i++) {
			nodes.push_back(Node(random() % 4, random() % 2 == 0));
			found.push_back(random() % 4 == 0);
		}
		expected = found;
		for (unsigned int i = 0; i < count; i++) {
			if (!found[i])
				continue;
			const unsigned int end = End(nodes, i);
			for (unsigned int under = i + 1; under < end; under++)
				expected[under] = true;
			for (int up = Parent(nodes, i); up >= 0; up = Parent(nodes, (unsigned int)up))
				expected[up] = true;
		}
		REQUIRE(Matching(nodes, found) == expected);
	}
}
