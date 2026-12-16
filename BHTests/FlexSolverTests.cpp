#include "doctest.h"
#include <vector>
#include "../BH/Drawing/Layout/FlexSolver.h"

/*
 * Where the things in a row or a column are laid, and how big each is made.
 */

using namespace Drawing::Flex;

TEST_CASE("Items that neither grow nor shrink are laid at their own sizes with the gap between") {
	std::vector<Span> spans = Distribute({ Item(30), Item(20), Item(40) }, 200, 6, JustifyStart);
	REQUIRE(spans.size() == 3);
	CHECK(spans[0].at == 0);
	CHECK(spans[0].size == 30);
	CHECK(spans[1].at == 36);
	CHECK(spans[1].size == 20);
	CHECK(spans[2].at == 62);
	CHECK(spans[2].size == 40);
}

TEST_CASE("Room left over goes to the item that grows, and what follows it lands at the far end") {
	// 30 and 40 and two gaps of 6 leave 118 of 200.
	std::vector<Span> spans = Distribute({ Item(30), Item(0, 1), Item(40) }, 200, 6, JustifyStart);
	CHECK(spans[1].at == 36);
	CHECK(spans[1].size == 118);
	CHECK(spans[2].at == 160);
	CHECK(spans[2].at + spans[2].size == 200);
}

TEST_CASE("Items that grow share the room by weight, and the odd pixels go to the first") {
	// 100 between weights of 1, 1 and 1: 33 each, and the one over to the first.
	std::vector<Span> spans = Distribute({ Item(0, 1), Item(0, 1), Item(0, 1) }, 100, 0, JustifyStart);
	CHECK(spans[0].size == 34);
	CHECK(spans[1].size == 33);
	CHECK(spans[2].size == 33);
	CHECK(spans[2].at + spans[2].size == 100);

	spans = Distribute({ Item(0, 3), Item(0, 1) }, 100, 0, JustifyStart);
	CHECK(spans[0].size == 75);
	CHECK(spans[1].size == 25);
}

TEST_CASE("An item that reaches its most leaves the rest of the room to the others") {
	// The first would take 100 of the 200 and may have 60, so the second has 140.
	std::vector<Span> spans = Distribute({ Item(0, 1, 0, 0, 60), Item(0, 1) }, 200, 0, JustifyStart);
	CHECK(spans[0].size == 60);
	CHECK(spans[1].size == 140);
	CHECK(spans[1].at == 60);
}

TEST_CASE("Room that is missing is taken from the items that shrink, down to their least") {
	// 120 and 80 in 150: 50 to lose, which only the first gives up.
	std::vector<Span> spans = Distribute({ Item(120, 0, 1, 40), Item(80) }, 150, 0, JustifyStart);
	CHECK(spans[0].size == 70);
	CHECK(spans[1].at == 70);
	CHECK(spans[1].size == 80);

	// It gives up no more than leaves it at its least, and the line runs over.
	spans = Distribute({ Item(120, 0, 1, 100), Item(80) }, 150, 0, JustifyStart);
	CHECK(spans[0].size == 100);
	CHECK(spans[1].at == 100);
}

TEST_CASE("Two items that shrink give room up by weight, one stopping at its least") {
	// 100 and 100 in 120: 80 to lose. Evenly that is 40 each, but the first
	// stops at 80, having given 20, and the second gives the other 60.
	std::vector<Span> spans = Distribute({ Item(100, 0, 1, 80), Item(100, 0, 1, 0) }, 120, 0, JustifyStart);
	CHECK(spans[0].size == 80);
	CHECK(spans[1].size == 40);
}

TEST_CASE("Room nothing grows into is placed by the justification") {
	const std::vector<Item> items = { Item(20), Item(20), Item(20) };

	std::vector<Span> spans = Distribute(items, 100, 0, JustifyCenter);
	CHECK(spans[0].at == 20);
	CHECK(spans[2].at == 60);

	spans = Distribute(items, 100, 0, JustifyEnd);
	CHECK(spans[0].at == 40);
	CHECK(spans[2].at + spans[2].size == 100);

	spans = Distribute(items, 100, 0, JustifyBetween);
	CHECK(spans[0].at == 0);
	CHECK(spans[1].at == 40);
	CHECK(spans[2].at + spans[2].size == 100);

	// 41 between two gaps: 21 and 20, so the last still ends where the line does.
	spans = Distribute(items, 101, 0, JustifyBetween);
	CHECK(spans[1].at == 41);
	CHECK(spans[2].at + spans[2].size == 101);
}

TEST_CASE("One item between nothing starts the line, and no items is no spans") {
	std::vector<Span> spans = Distribute({ Item(20) }, 100, 6, JustifyBetween);
	REQUIRE(spans.size() == 1);
	CHECK(spans[0].at == 0);
	CHECK(Distribute({}, 100, 6, JustifyStart).empty());
}

TEST_CASE("What a line comes to at its own size and at its least") {
	const std::vector<Item> items = { Item(30), Item(120, 0, 1, 40), Item(0, 1, 0, 10) };
	// The last has no size of its own but is never drawn under 10.
	CHECK(NaturalSize(items, 6) == 30 + 120 + 10 + 12);
	CHECK(MinimumSize(items, 6) == 30 + 40 + 10 + 12);
	CHECK(NaturalSize({}, 6) == 0);
}

TEST_CASE("An item is placed across the line by its alignment") {
	CHECK(Across(10, 22, AlignStart).at == 0);
	CHECK(Across(10, 22, AlignStart).size == 10);
	CHECK(Across(10, 22, AlignCenter).at == 6);
	CHECK(Across(10, 22, AlignEnd).at == 12);
	CHECK(Across(10, 22, AlignStretch).at == 0);
	CHECK(Across(10, 22, AlignStretch).size == 22);
	// Taller than the room, it starts at the top rather than above it.
	CHECK(Across(30, 22, AlignCenter).at == 0);
	CHECK(Across(30, 22, AlignEnd).at == 0);
}

TEST_CASE("Items aligned by their text share one line of text") {
	// A box whose text is 3 down and a label whose text is at its top, on a
	// line 3 down: the box at the top and the label 3 down.
	CHECK(Across(14, 22, AlignText, 3, 3).at == 0);
	CHECK(Across(10, 22, AlignText, 0, 3).at == 3);
	CHECK(Across(18, 22, AlignText, 5, 3).at == 0);
}

TEST_CASE("A line that wraps takes as many items as fit, and breaks before the one that does not") {
	// 50 + 6 + 50 fits in 110, and a third would not.
	CHECK(Wrap({ Item(50), Item(50), Item(50) }, 110, 6) == std::vector<int>({ 2, 1 }));
	CHECK(Wrap({ Item(50), Item(50), Item(50) }, 200, 6) == std::vector<int>({ 3 }));
	CHECK(Wrap({ Item(50), Item(50), Item(50) }, 105, 6) == std::vector<int>({ 1, 1, 1 }));
	CHECK(Wrap({}, 100, 6).empty());
}

TEST_CASE("An item longer than the room has a line to itself") {
	CHECK(Wrap({ Item(300), Item(20), Item(20) }, 100, 6) == std::vector<int>({ 1, 2 }));
	CHECK(Wrap({ Item(20), Item(300) }, 100, 6) == std::vector<int>({ 1, 1 }));
}

TEST_CASE("An item that grows from nothing is counted at its least when lines are broken") {
	// Two halves of a row, each at least 120 wide: side by side in 250, and one
	// under the other in 240.
	const std::vector<Item> halves = { Item(0, 1, 0, 120), Item(0, 1, 0, 120) };
	CHECK(Wrap(halves, 250, 10) == std::vector<int>({ 2 }));
	CHECK(Wrap(halves, 240, 10) == std::vector<int>({ 1, 1 }));
	// And one that gives room up at the least it can be drawn at.
	CHECK(Wrap({ Item(200, 0, 1, 80), Item(100) }, 190, 10) == std::vector<int>({ 2 }));
}

namespace {
	// An item made from a rule, and how often the thing itself was measured for it.
	struct Asked {
		Item item;
		int own, smallest;
	};

	Asked Ask(int basis, int grow, int shrink, int least) {
		Asked asked = { Item(), 0, 0 };
		asked.item = Measured(basis, grow, shrink, least, -1,
			[&]() { asked.own++; return 70; }, [&]() { asked.smallest++; return 25; });
		return asked;
	}
}

TEST_CASE("Something with a size and a least of its rule's own is never measured") {
	// A pane of a fixed width, and one that takes the room left over.
	for (const Asked& asked : { Ask(120, 0, 0, -1), Ask(0, 1, 0, 0), Ask(0, 1, 0, -1), Ask(120, 0, 1, 40) }) {
		CHECK(asked.own == 0);
		CHECK(asked.smallest == 0);
	}
	CHECK(Ask(120, 0, 0, -1).item.least == 120);
	CHECK(Ask(0, 1, 0, -1).item.least == 0);
	CHECK(Ask(120, 0, 1, 40).item.least == 40);
}

TEST_CASE("Something as long as it measures is measured once, and for its least only to shrink") {
	Asked kept = Ask(-1, 0, 0, -1);
	CHECK(kept.item.basis == 70);
	CHECK(kept.item.least == 70);
	CHECK(kept.own == 1);
	CHECK(kept.smallest == 0);

	Asked shrinks = Ask(-1, 0, 1, -1);
	CHECK(shrinks.item.basis == 70);
	CHECK(shrinks.item.least == 25);
	CHECK(shrinks.own == 1);
	CHECK(shrinks.smallest == 1);
}
