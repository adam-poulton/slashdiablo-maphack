#pragma once
#include <algorithm>
#include <vector>
#include "ListTree.h"

namespace Drawing {
	// Where a row being carried over a list would land. The rows stay as they are
	// meanwhile, the one carried among them, so it lands in a gap between two of
	// them. The place it is given is counted as it will be once it has landed, so
	// in the list the row came from it is counted without the row.
	//
	// Pure, so it can be tested without the game.
	namespace ListDrag {
		// The gap nearest the middle of a carried row, of the ones in view in a list
		// whose rows start at top: those above the rows from first up to last, and
		// the one below them. A gap goes by the row it is above.
		inline unsigned int GapAt(int middle, int top, unsigned int rowHeight,
				unsigned int first, unsigned int last) {
			if (rowHeight == 0 || middle <= top)
				return first;
			const unsigned int gap = first + ((unsigned int)(middle - top) + rowHeight / 2) / rowHeight;
			return gap < last ? gap : last;
		}

		// The place a row let go of in a gap has once it has landed. Carried is where
		// in the same list it was, or -1 for a row from another. The gaps above and
		// below a row are both the place it has already.
		inline unsigned int PlaceIn(unsigned int gap, int carried) {
			return carried >= 0 && (int)gap > carried ? gap - 1 : gap;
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
		//
		// With locked given, a locked row stays where it is, as does a group with one
		// in it, a locked group takes no rows, and nothing goes up past a locked row it
		// is under. The rows of a locked group are given as locked themselves.
		inline std::vector<Landing> Landings(const std::vector<ListTree::Node>& nodes,
				const std::vector<bool>& movable, unsigned int row,
				const std::vector<bool>& locked = std::vector<bool>()) {
			std::vector<Landing> landings;
			if (row >= nodes.size())
				return landings;
			auto isLocked = [&](unsigned int each) { return each < locked.size() && locked[each]; };
			for (unsigned int each = row; each < ListTree::End(nodes, row); each++)
				if (isLocked(each))
					return landings;
			// The first row it can be put above.
			unsigned int clear = row;
			while (clear > 0 && !isLocked(clear - 1))
				clear--;

			const unsigned int depth = nodes[row].depth;
			auto land = [&](int parent, unsigned int at, unsigned int before) {
				if (before >= clear && (parent < 0 || !isLocked((unsigned int)parent)))
					landings.push_back({ parent, at, before });
			};
			auto among = [&](int parent, unsigned int from, unsigned int end) {
				unsigned int at = 0, each = from;
				while (each < end && (parent >= 0 || movable[each])) {
					land(parent, at, each);
					if (each != row)
						at++;
					each = ListTree::End(nodes, each);
				}
				land(parent, at, each);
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
