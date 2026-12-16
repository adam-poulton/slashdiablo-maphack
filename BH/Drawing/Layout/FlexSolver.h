#pragma once
#include <vector>

/*
 * The arithmetic of laying things along a line and across it, which is all a
 * row or a column of controls is. Kept apart from the hooks it places so that it
 * can be worked through without a game: it is given sizes and gives back
 * positions, and knows nothing of what is being placed.
 */
namespace Drawing {
namespace Flex {

// One thing laid along the line.
struct Item {
	int basis;		// the size it would like
	int grow;		// its share of room left over, 0 to take none
	int shrink;		// its share of room that is missing, 0 to give none up
	int least;		// the least it is drawn at
	int most;		// the most, or a negative number for no limit

	Item(int basis = 0, int grow = 0, int shrink = 0, int least = 0, int most = -1) :
		basis(basis), grow(grow), shrink(shrink), least(least), most(most) {};
};

// The item for something that says what it would like as a size or, below zero,
// as whatever it measures, and its least as a size or, below zero, as its own.
// Its own least is what it can be drawn down to where it gives room up, nothing
// where it only takes what is left over, and otherwise the size it would like.
//
// own and smallest measure it, and are asked only where the answer is used:
// measuring a container measures everything in it, so a size asked for and not
// used is paid for again at every container it is inside.
template <typename Own, typename Smallest>
Item Measured(int basis, int grow, int shrink, int least, int most, Own own, Smallest smallest) {
	if (basis < 0)
		basis = own();
	if (least < 0)
		least = shrink > 0 ? smallest() : (grow > 0 ? 0 : basis);
	return Item(basis, grow, shrink, least, most);
}

// Where one thing ended up: how far along, and how long.
struct Span {
	int at;
	int size;
};

// Where the items go when there is room they do not take.
enum Justify { JustifyStart, JustifyCenter, JustifyEnd, JustifyBetween };

// Where an item sits across the line. Text puts the item's own line of text on
// the line the row shares, so a label, a box and a tick read as one line however
// tall each is drawn.
enum Align { AlignStart, AlignCenter, AlignEnd, AlignStretch, AlignText };

inline int Bounded(const Item& item, int size) {
	if (item.most >= 0 && size > item.most)
		size = item.most;
	return size < item.least ? item.least : size;
}

// What the items come to at the sizes they would like, gaps included.
inline int NaturalSize(const std::vector<Item>& items, int gap) {
	int size = items.empty() ? 0 : gap * ((int)items.size() - 1);
	for (const Item& item : items)
		size += Bounded(item, item.basis);
	return size;
}

// The least the items can be laid in: each at the size it would like, or at
// its least where it gives room up.
inline int MinimumSize(const std::vector<Item>& items, int gap) {
	int size = items.empty() ? 0 : gap * ((int)items.size() - 1);
	for (const Item& item : items)
		size += item.shrink > 0 ? item.least : Bounded(item, item.basis);
	return size;
}

// Breaks the items into lines no longer than the room there is, in order. A
// line takes as many as fit at the least each can be laid at, a gap between each
// and the next, and always at least one, so an item longer than the room has a
// line to itself. Answers how many items each line holds.
inline std::vector<int> Wrap(const std::vector<Item>& items, int available, int gap) {
	std::vector<int> lines;
	int count = 0, used = 0;
	for (const Item& item : items) {
		const int size = item.shrink > 0 ? item.least : Bounded(item, item.basis);
		if (count > 0 && used + gap + size > available) {
			lines.push_back(count);
			count = 0;
			used = 0;
		}
		used += (count > 0 ? gap : 0) + size;
		count++;
	}
	if (count > 0)
		lines.push_back(count);
	return lines;
}

// Lays the items along a line of the given length, in order, a gap between each
// and the next.
//
// Room left over is shared among the items that grow, by weight, and room that
// is missing is taken from the items that shrink, by weight. An item that
// reaches its limit is held there and the rest is shared again among the
// others. The pixels that do not divide go one each to the first items in line,
// so nothing is lost to rounding. Room nothing grows into is placed by the
// justification, and items that cannot be shrunk into the line run past its end.
inline std::vector<Span> Distribute(const std::vector<Item>& items, int available, int gap,
		Justify justify) {
	const int count = (int)items.size();
	std::vector<Span> spans(count);
	if (count == 0)
		return spans;

	std::vector<int> sizes(count);
	std::vector<bool> held(count, false);
	int free = available - gap * (count - 1);
	for (int i = 0; i < count; i++) {
		sizes[i] = Bounded(items[i], items[i].basis);
		free -= sizes[i];
	}

	while (free != 0) {
		const bool growing = free > 0;
		int weights = 0;
		for (int i = 0; i < count; i++)
			if (!held[i])
				weights += growing ? items[i].grow : items[i].shrink;
		if (weights <= 0)
			break;

		const int room = growing ? free : -free;
		int spare = room;
		for (int i = 0; i < count; i++)
			if (!held[i])
				spare -= room * (growing ? items[i].grow : items[i].shrink) / weights;

		bool limited = false;
		for (int i = 0; i < count; i++) {
			const int weight = held[i] ? 0 : (growing ? items[i].grow : items[i].shrink);
			if (weight == 0)
				continue;
			int share = room * weight / weights;
			if (spare > 0) {
				share++;
				spare--;
			}
			const int wanted = sizes[i] + (growing ? share : -share);
			const int given = Bounded(items[i], wanted);
			if (given != wanted) {
				held[i] = true;
				limited = true;
			}
			free -= given - sizes[i];
			sizes[i] = given;
		}
		// With nothing held at a limit the whole of the room went out, to the
		// pixel. Otherwise what the held items could not take is shared again.
		if (!limited)
			break;
	}

	int at = 0, between = 0, spare = 0;
	if (free > 0) {
		if (justify == JustifyCenter)
			at = free / 2;
		else if (justify == JustifyEnd)
			at = free;
		else if (justify == JustifyBetween && count > 1) {
			between = free / (count - 1);
			spare = free % (count - 1);
		}
	}
	for (int i = 0; i < count; i++) {
		spans[i].at = at;
		spans[i].size = sizes[i];
		at += sizes[i] + gap + between + (i < spare ? 1 : 0);
	}
	return spans;
}

// Places one item across the line. Stretched, it takes the whole of the room;
// otherwise it keeps its own size and is put at the start, the middle or the
// end. An item aligned by its text is put so that its line of text, which is
// inset from its own top, lands on the line given.
inline Span Across(int natural, int available, Align align, int inset = 0, int line = 0) {
	Span span = { 0, natural };
	switch (align) {
		case AlignStretch:
			span.size = available;
			break;
		case AlignCenter:
			span.at = available > natural ? (available - natural) / 2 : 0;
			break;
		case AlignEnd:
			span.at = available > natural ? available - natural : 0;
			break;
		case AlignText:
			span.at = line > inset ? line - inset : 0;
			break;
		default:
			break;
	}
	return span;
}

}
}
