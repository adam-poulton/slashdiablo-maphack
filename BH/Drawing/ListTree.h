#pragma once
#include <cctype>
#include <string>
#include <vector>

namespace Drawing {
	// Which rows of a list that nests are shown: rows under groups that fold, to
	// any depth, and the rows a search leaves. Shared by every list that nests, so
	// folding and searching one works as it does any other.
	//
	// The rows are given in reading order: a group, then everything under it,
	// each one deeper than the group it is directly under. The first row after a
	// group that is no deeper than the group is no longer under it.
	//
	// Pure, so it can be tested without the game.
	namespace ListTree {
		struct Node {
			unsigned int depth;
			bool group;

			Node(unsigned int depth = 0, bool group = false) : depth(depth), group(group) {}
		};

		// One past the last row under a group. A row that is not a group holds
		// nothing, whatever follows it.
		inline unsigned int End(const std::vector<Node>& nodes, unsigned int row) {
			unsigned int end = row + 1;
			if (row >= nodes.size() || !nodes[row].group)
				return end;
			while (end < nodes.size() && nodes[end].depth > nodes[row].depth)
				end++;
			return end;
		}

		// The group a row is directly under, or -1 for a row under none.
		inline int Parent(const std::vector<Node>& nodes, unsigned int row) {
			if (row >= nodes.size())
				return -1;
			for (unsigned int i = row; i > 0; i--) {
				const Node& above = nodes[i - 1];
				if (above.depth < nodes[row].depth)
					return above.group ? (int)(i - 1) : -1;
			}
			return -1;
		}

		// What a folded group hides, counted as the rows under it, however deep,
		// that are not groups themselves. With keep given, only those it keeps.
		inline unsigned int CountUnder(const std::vector<Node>& nodes, unsigned int row,
				const std::vector<bool>& keep = std::vector<bool>()) {
			unsigned int count = 0;
			const unsigned int end = End(nodes, row);
			for (unsigned int i = row + 1; i < end; i++)
				if (!nodes[i].group && (keep.empty() || (i < keep.size() && keep[i])))
					count++;
			return count;
		}

		// The rows shown, as ascending indices: every row but those under a
		// folded group, and with keep given, only the rows it keeps. folded and
		// keep are parallel to nodes, and a row past the end of folded is open.
		inline std::vector<unsigned int> Shown(const std::vector<Node>& nodes,
				const std::vector<bool>& folded, const std::vector<bool>& keep = std::vector<bool>()) {
			std::vector<unsigned int> shown;
			unsigned int i = 0;
			while (i < nodes.size()) {
				if (!keep.empty() && (i >= keep.size() || !keep[i])) {
					i++;
					continue;
				}
				shown.push_back(i);
				bool closed = nodes[i].group && i < folded.size() && folded[i];
				i = closed ? End(nodes, i) : i + 1;
			}
			return shown;
		}

		// What a search keeps, given the rows it found: each of them, every group
		// above one so that it is still seen in its place, and everything under a
		// group that was found itself. Each row is looked at a fixed number of
		// times, as a list can hold thousands under one group.
		inline std::vector<bool> Matching(const std::vector<Node>& nodes,
				const std::vector<bool>& found) {
			std::vector<bool> keep(nodes.size(), false);
			std::vector<int> parent(nodes.size(), -1);
			std::vector<unsigned int> above;	// each deeper than the one before it
			unsigned int until = 0;				// the end of the last group found
			for (unsigned int i = 0; i < nodes.size(); i++) {
				while (!above.empty() && nodes[above.back()].depth >= nodes[i].depth)
					above.pop_back();
				if (!above.empty() && nodes[above.back()].group)
					parent[i] = (int)above.back();
				above.push_back(i);

				if (i < until)
					keep[i] = true;
				if (keep[i] || i >= found.size() || !found[i])
					continue;
				keep[i] = true;
				until = End(nodes, i);
				// What is above a row that is kept is kept already.
				for (int up = parent[i]; up >= 0 && !keep[up]; up = parent[up])
					keep[up] = true;
			}
			return keep;
		}

		// Keeps one more row, with every group above it.
		inline void Keep(const std::vector<Node>& nodes, std::vector<bool>& keep, unsigned int row) {
			for (int each = (int)row; each >= 0 && each < (int)keep.size();
					each = Parent(nodes, (unsigned int)each))
				keep[each] = true;
		}

		// The row to go to from one that is taken out: the next one shown in the same
		// group, or with none after it the one before, or with none at all the group,
		// which is -1 for a row under none.
		inline int Neighbour(const std::vector<Node>& nodes, const std::vector<unsigned int>& shown,
				unsigned int row) {
			const int parent = Parent(nodes, row);
			int before = -1;
			for (unsigned int each : shown) {
				if (each == row || Parent(nodes, each) != parent)
					continue;
				if (each > row)
					return (int)each;
				before = (int)each;
			}
			return before >= 0 ? before : parent;
		}

		// A search as it is matched: without the spaces around it, and in lower
		// case, as Finds() wants it.
		inline std::string Needle(const std::string& typed) {
			size_t from = typed.find_first_not_of(' ');
			if (from == std::string::npos)
				return std::string();
			size_t to = typed.find_last_not_of(' ');
			std::string needle = typed.substr(from, to - from + 1);
			for (char& c : needle)
				c = (char)std::tolower((unsigned char)c);
			return needle;
		}

		// Whether a row's text holds what was searched for, whatever its case.
		// An empty needle finds every row.
		inline bool Finds(const std::string& text, const std::string& needle) {
			if (needle.empty())
				return true;
			std::string lower = text;
			for (char& c : lower)
				c = (char)std::tolower((unsigned char)c);
			return lower.find(needle) != std::string::npos;
		}
	}
}
