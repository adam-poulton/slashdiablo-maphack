#pragma once
#include <algorithm>
#include <vector>
#include "FlexSolver.h"

/*
 * How a width is cut into the columns a panel is laid in, for the panels whose
 * columns come and go with it. Kept apart from the hooks, as the solver is, so it
 * can be worked through without a game.
 */
namespace Drawing {
namespace Columns {

// A list beside what it picks from: a share of the width, between the least its
// names read in and the most they have a use for.
inline int Side(int width, int percent, int least, int most) {
	return (std::min)(most, (std::max)(least, width * percent / 100));
}

// Fields that go two to a row, every second one starting in one column.
struct Pair {
	int first;		// the width of the first column, the whole of it where there is one
	int second;		// where the second starts, or 0 where a row's fields go one under the other
};

// Half the width each where the widest field of the second fits in a half, and
// otherwise the first only as wide as its own widest.
inline Pair Fields(int width, int gap, int firstNeeds, int secondNeeds) {
	Pair pair = { width, 0 };
	if (firstNeeds + gap + secondNeeds > width)
		return pair;
	const int half = (width - gap) / 2;
	pair.first = secondNeeds <= half ? (std::max)(firstNeeds, half) : firstNeeds;
	pair.second = pair.first + gap;
	return pair;
}

// A form with a preview at its right, in two columns where both fit beside the
// preview at its least, and otherwise in one.
struct Previewed {
	int column;			// the width each column of the form has at least
	int second;			// where the second starts, or 0 where there is one
	int previewAt;
	int previewWidth;
};

inline Previewed WithPreview(int width, int gap, int needs, int previewLeast, int previewMost) {
	const int columns = 2 * (needs + gap) + previewLeast <= width ? 2 : 1;
	std::vector<Flex::Item> items(columns, Flex::Item(needs, 1, 0, needs));
	items.push_back(Flex::Item(previewLeast, 1, 0, previewLeast, previewMost));
	const std::vector<Flex::Span> spans = Flex::Distribute(items, width, gap, Flex::JustifyStart);
	// The pixels that do not divide go to the first column, so the last has the
	// width they all have.
	Previewed shared = { spans[columns - 1].size, columns == 2 ? spans[1].at : 0, spans.back().at,
		spans.back().size };
	return shared;
}

// Where a run of rows is broken to go in two columns that end as level as they
// can, the first no shorter than the second: the row the second starts with, or
// the number of rows where they all go in one. Only a row that stands by itself
// can start the second; the others belong under the row before them.
inline int Break(const std::vector<int>& heights, const std::vector<bool>& stands) {
	const int count = (int)heights.size();
	int whole = 0;
	for (int height : heights)
		whole += height;
	int before = 0;
	for (int i = 0; i < count; i++) {
		if (i > 0 && stands[i] && 2 * before >= whole)
			return i;
		before += heights[i];
	}
	return count;
}

}
}
