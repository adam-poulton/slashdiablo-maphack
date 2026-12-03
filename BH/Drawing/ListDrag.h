#pragma once
#include <algorithm>
#include <vector>
#include "ListTree.h"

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

		// A place a row of a list that nests can be put: the group it would be
		// in, or -1 for none, where among that group's rows, and the row it would
		// be straight above, which is one past the last at the end of the list.
		struct Landing {
			int parent;
			unsigned int at;
			unsigned int before;

			bool IsSamePlace(const Landing& other) const {
				return parent == other.parent && at == other.at;
			}
		};

		// Everywhere a row can be put, from the top down. It stays as deep as it
		// is: a row in a group can go to any place in any group as deep, and one
		// in none to any place among the rows either side of it that can be moved
		// too. What is under a group goes with it. The place the row has already
		// comes twice, above it and below it.
		inline std::vector<Landing> Landings(const std::vector<ListTree::Node>& nodes,
				const std::vector<bool>& movable, unsigned int row) {
			std::vector<Landing> landings;
			if (row >= nodes.size())
				return landings;
			const unsigned int depth = nodes[row].depth;
			auto among = [&](int parent, unsigned int from, unsigned int end) {
				unsigned int at = 0, each = from;
				while (each < end && (parent >= 0 || movable[each])) {
					landings.push_back({ parent, at, each });
					if (each != row)
						at++;
					each = ListTree::End(nodes, each);
				}
				landings.push_back({ parent, at, each });
			};

			if (depth == 0) {
				unsigned int from = row;
				for (unsigned int up = row; up > 0; up--) {
					if (nodes[up - 1].depth > 0)
						continue;
					if (!movable[up - 1])
						break;
					from = up - 1;
				}
				among(-1, from, (unsigned int)nodes.size());
				return landings;
			}
			for (unsigned int group = 0; group < nodes.size(); group++)
				if (nodes[group].group && nodes[group].depth + 1 == depth)
					among((int)group, group + 1, ListTree::End(nodes, group));
			return landings;
		}

		// Which landing is the place a row has already, or -1 for a row with none.
		inline int Here(const std::vector<Landing>& landings, unsigned int row) {
			for (unsigned int i = 0; i < landings.size(); i++)
				if (landings[i].before == row)
					return (int)i;
			return -1;
		}

		// Which landing is the next place up or down from where a row is, or -1
		// where there is none.
		inline int Beside(const std::vector<Landing>& landings, unsigned int row, int step) {
			const int here = Here(landings, row);
			for (int i = here + step; here >= 0 && i >= 0 && i < (int)landings.size(); i += step)
				if (!landings[i].IsSamePlace(landings[here]))
					return i;
			return -1;
		}
	}
}
