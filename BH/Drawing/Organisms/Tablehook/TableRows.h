#pragma once
#include <algorithm>
#include <cctype>
#include <string>
#include <vector>

/*
 * The arithmetic under a table: the order its rows are read in once a column
 * sorts them, and which of them are on screen where each is as tall as what is
 * in it. Kept apart from the hook that draws them so it can be worked through
 * without a game.
 */
namespace Drawing {
namespace TableRows {

// What one cell is sorted by: its words, or a number where it says one, since
// "9" is read before "10" and sorted after it.
struct Key {
	std::string text;
	bool numbered;
	int number;

	Key() : numbered(false), number(0) {};
	Key(const std::string& text) : text(text), numbered(false), number(0) {};
	Key(const std::string& text, int number) : text(text), numbered(true), number(number) {};
};

// How a table's rows are ordered: as they were given, or by one column.
struct Sort {
	int column;			// -1 for the order the rows were given in
	bool descending;

	Sort() : column(-1), descending(false) {};
	Sort(int column, bool descending) : column(column), descending(descending) {};

	bool operator==(const Sort& other) const {
		return column == other.column && (column < 0 || descending == other.descending);
	};
};

// What a click on a column's heading makes of the order: that column upwards,
// then downwards, then the order the rows were given in again, which is one
// nothing else in the table can ask for.
inline Sort Next(const Sort& current, int column) {
	if (current.column != column)
		return Sort(column, false);
	return current.descending ? Sort() : Sort(column, true);
}

inline int CompareText(const std::string& one, const std::string& other) {
	const size_t shared = (std::min)(one.length(), other.length());
	for (size_t i = 0; i < shared; i++) {
		const int a = std::tolower((unsigned char)one[i]);
		const int b = std::tolower((unsigned char)other[i]);
		if (a != b)
			return a < b ? -1 : 1;
	}
	return one.length() == other.length() ? 0 : (one.length() < other.length() ? -1 : 1);
}

// Numbers by their size and ahead of words, and words whatever their case. A
// cell with nothing in it is after every cell that has something, whichever way
// the column is sorted, so that what is there to be read is read first.
inline int Compare(const Key& one, const Key& other, bool descending) {
	const bool oneEmpty = !one.numbered && one.text.empty();
	const bool otherEmpty = !other.numbered && other.text.empty();
	if (oneEmpty || otherEmpty)
		return oneEmpty == otherEmpty ? 0 : (oneEmpty ? 1 : -1);

	int order;
	if (one.numbered != other.numbered)
		order = one.numbered ? -1 : 1;
	else if (one.numbered)
		order = one.number == other.number ? 0 : (one.number < other.number ? -1 : 1);
	else
		order = CompareText(one.text, other.text);
	return descending ? -order : order;
}

// The rows in the order a column's keys put them in, as places among the rows
// given. Rows the column cannot tell apart keep the order they were given in,
// whichever way it is sorted.
inline std::vector<unsigned int> Ordered(const std::vector<Key>& keys, bool descending) {
	std::vector<unsigned int> order(keys.size());
	for (unsigned int i = 0; i < order.size(); i++)
		order[i] = i;
	std::stable_sort(order.begin(), order.end(), [&keys, descending](unsigned int one, unsigned int other) {
		return Compare(keys[one], keys[other], descending) < 0;
	});
	return order;
}

// A run of a table's rows under a heading of their own: what the heading says,
// and the first of the rows under it, which go on to the first row of the next
// section. Sections are given in the order their rows are.
struct Section {
	std::string label;
	unsigned int first;

	Section() : first(0) {};
	Section(const std::string& label, unsigned int first) : label(label), first(first) {};
};

// The sections of rows that each say what they are under, where the rows under
// one heading are together: a section starts wherever what is said changes.
inline std::vector<Section> Runs(const std::vector<std::string>& labels) {
	std::vector<Section> sections;
	for (unsigned int row = 0; row < labels.size(); row++) {
		if (row == 0 || labels[row] != labels[row - 1])
			sections.push_back(Section(labels[row], row));
	}
	return sections;
}

// The order that brings the rows saying the same thing together, for Runs() to
// head. What is said is in the order `ranked` has it, and after that whatever
// `ranked` leaves out, by name. Rows that say the same keep the order they
// were given in.
inline std::vector<unsigned int> Gathered(const std::vector<std::string>& labels,
		const std::vector<std::string>& ranked) {
	auto rank = [&ranked](const std::string& label) {
		return (size_t)(std::find(ranked.begin(), ranked.end(), label) - ranked.begin());
	};
	std::vector<unsigned int> order(labels.size());
	for (unsigned int i = 0; i < order.size(); i++)
		order[i] = i;
	std::stable_sort(order.begin(), order.end(), [&](unsigned int one, unsigned int other) {
		const size_t a = rank(labels[one]), b = rank(labels[other]);
		if (a != b)
			return a < b;
		return a == ranked.size() && CompareText(labels[one], labels[other]) < 0;
	});
	return order;
}

// One line of what a table scrolls through: a row, or a section's heading.
struct Line {
	int section;	// the section it heads or is in, -1 for a row under no heading
	int row;		// -1 for a heading

	Line() : section(-1), row(-1) {};
	Line(int section, int row) : section(section), row(row) {};

	bool IsHeading() const { return row < 0 && section >= 0; };
	bool IsRow() const { return row >= 0; };
	bool operator==(const Line& other) const { return section == other.section && row == other.row; };
	bool operator!=(const Line& other) const { return !(*this == other); };
};

// The lines of a table from the top: the rows under no heading, then each
// section's heading with its rows under it, unless it is folded. `order` is
// every row in the order the table's column puts them, so a section's rows are
// sorted among themselves and the sections stay where they were given. A
// section past the end of `folded` is open.
inline std::vector<Line> Lines(const std::vector<Section>& sections, const std::vector<bool>& folded,
		const std::vector<unsigned int>& order) {
	const unsigned int count = (unsigned int)order.size();
	std::vector<int> sectionOf(count, -1);
	for (unsigned int s = 0; s < sections.size(); s++) {
		const unsigned int end = s + 1 < sections.size() ? sections[s + 1].first : count;
		for (unsigned int row = sections[s].first; row < end && row < count; row++)
			sectionOf[row] = (int)s;
	}

	std::vector<std::vector<unsigned int>> under(sections.size() + 1);
	for (unsigned int row : order) {
		if (row < count)
			under[sectionOf[row] + 1].push_back(row);
	}

	std::vector<Line> lines;
	lines.reserve(count + sections.size());
	for (unsigned int row : under[0])
		lines.push_back(Line(-1, (int)row));
	for (unsigned int s = 0; s < sections.size(); s++) {
		lines.push_back(Line((int)s, -1));
		if (s < folded.size() && folded[s])
			continue;
		for (unsigned int row : under[s + 1])
			lines.push_back(Line((int)s, (int)row));
	}
	return lines;
}

// How many rows are under a section's heading, folded or not.
inline unsigned int CountIn(const std::vector<Section>& sections, unsigned int section,
		unsigned int rows) {
	if (section >= sections.size() || sections[section].first >= rows)
		return 0;
	const unsigned int end = section + 1 < sections.size() ? sections[section + 1].first : rows;
	return (std::min)(end, rows) - sections[section].first;
}

// Where a line is among those shown, or -1 for one that is folded away.
inline int PlaceOf(const std::vector<Line>& lines, const Line& line) {
	for (unsigned int place = 0; place < lines.size(); place++) {
		if (lines[place] == line)
			return (int)place;
	}
	return -1;
}

// How many rows are whole within the room, counted from the first shown. One
// at least where there is a row to show: a row taller than the room would
// otherwise never be reached.
inline unsigned int Fitting(const std::vector<unsigned int>& heights, unsigned int first,
		unsigned int room) {
	unsigned int used = 0, count = 0;
	for (unsigned int row = first; row < heights.size(); row++) {
		if (used + heights[row] > room)
			break;
		used += heights[row];
		count++;
	}
	if (count == 0 && first < heights.size())
		count = 1;
	return count;
}

// The furthest down the rows can start and still end with the last of them whole
// at the foot of the room, so that scrolling stops there and does not run on
// into space.
inline unsigned int LastStart(const std::vector<unsigned int>& heights, unsigned int room) {
	unsigned int used = 0;
	for (unsigned int row = (unsigned int)heights.size(); row-- > 0; ) {
		if (used + heights[row] > room)
			return (std::min)(row + 1, (unsigned int)heights.size() - 1);
		used += heights[row];
	}
	return 0;
}

// The first row to show so that a row is whole on screen, moving the view as
// little as that takes: not at all for a row already on it.
inline unsigned int Reveal(const std::vector<unsigned int>& heights, unsigned int first,
		unsigned int room, unsigned int row) {
	if (row >= heights.size())
		return first;
	if (row < first)
		return row;
	while (first < row && row >= first + Fitting(heights, first, room))
		first++;
	return first;
}

// The row a point so far below the top of the first shown is on, among so many
// shown, or -1 where it is past the last of them.
inline int At(const std::vector<unsigned int>& heights, unsigned int first, unsigned int count,
		int below) {
	if (below < 0)
		return -1;
	unsigned int top = 0;
	for (unsigned int row = first; row < first + count && row < heights.size(); row++) {
		if ((unsigned int)below < top + heights[row])
			return (int)row;
		top += heights[row];
	}
	return -1;
}

}
}
