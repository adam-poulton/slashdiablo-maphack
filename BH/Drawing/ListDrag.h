#pragma once
#include <algorithm>
#include <vector>

namespace Drawing {
	// Where a row being carried over a list would land, and how the list is drawn
	// meanwhile: with a slot open where the row would stand. A place is counted as
	// it will be once the row has landed, so in the list the row came from it is
	// counted without the row.
	//
	// Pure, so it can be tested without the game.
	namespace ListDrag {
		// What stands for the slot among the rows drawn.
		const int Slot = -1;

		// The place the middle of a carried row is over, of a list whose rows
		// start at top and whose view starts at its row first. Rows is how many
		// there are beside the one carried: past the last of them is the end.
		inline unsigned int PlaceAt(int middle, int top, unsigned int rowHeight,
				unsigned int first, unsigned int rows) {
			if (rowHeight == 0)
				return 0;
			const int over = middle < top ? 0 : (middle - top) / (int)rowHeight;
			const unsigned int place = first + (unsigned int)over;
			return place < rows ? place : rows;
		}

		// The rows to draw, in order, of a list of so many: less the one carried,
		// and with the slot at its place. Either is -1 for a list without it.
		inline std::vector<int> Order(unsigned int rows, int carried, int slot) {
			std::vector<int> order;
			order.reserve(rows + 1);
			for (unsigned int row = 0; row < rows; row++)
				if ((int)row != carried)
					order.push_back((int)row);
			if (slot >= 0) {
				const size_t at = (size_t)slot < order.size() ? (size_t)slot : order.size();
				order.insert(order.begin() + at, Slot);
			}
			return order;
		}

		// Moves one of some things to another place, counted as it is once it is
		// there. The ones between close up or make room.
		template <typename T>
		void Move(std::vector<T>& things, unsigned int from, unsigned int to) {
			if (from >= things.size() || to >= things.size())
				return;
			if (from < to)
				std::rotate(things.begin() + from, things.begin() + from + 1, things.begin() + to + 1);
			else
				std::rotate(things.begin() + to, things.begin() + from, things.begin() + from + 1);
		}
	}
}
