#pragma once
#include <vector>

/*
 * Where items are put down for their labels to be looked at on the ground: near
 * enough together for many to be in view, and each far enough from the next that
 * no label is over another.
 *
 * They lie in rows as items do that drop together, each row round the middle of the
 * ground, so that its items are between those of the next and not in columns.
 *
 * Pure. Everything is in pixels of the screen.
 */
namespace GroundSpots {
	// The room an item and its label take about the point it lies at. Every side is
	// counted from there.
	struct Room {
		int left, right, above, below;
	};

	struct Spot {
		int x, y;		// from the middle of the ground's width, and from the top of it
	};

	struct Ground {
		std::vector<Spot> spots;		// one for each item, in order
		std::vector<int> rows;			// how far down each row of them starts
		int height;						// how much of it they take

		Ground() : height(0) {}
	};

	// Puts items down on ground so wide, with so much clear between each and the next
	// both ways. One with no room beside the others starts a row, and is alone in it
	// where it is wider than the ground.
	Ground Lay(const std::vector<Room>& items, int width, int clearX, int clearY);

	// A place on a way from the first to the last, which are on either side of 0,
	// brought nearer 0 in proportion where the way goes further from it than most.
	int Within(int at, int first, int last, int most);
}
