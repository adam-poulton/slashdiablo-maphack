#pragma once
#include <vector>

namespace Drawing {

// Where one tab of a strip is: how far in from the strip's left, and how wide.
// A tab that is not shown has no width.
struct TabSpan {
	unsigned int x, width;
};

// Lays the tabs of a strip side by side, in order, with nothing between them.
//
// With no width to fill, each is as wide as its label and the padding either
// side of it. With one, each is as wide as its label and an equal share of
// what the labels leave of it, so the labels are evenly spaced however their
// lengths differ. The pixels that do not divide go one each to the first tabs,
// so the last ends exactly where the strip does. Labels too long for the
// width share it equally.
inline std::vector<TabSpan> LayTabs(const std::vector<unsigned int>& labelWidths,
		const std::vector<bool>& shown, unsigned int padding, unsigned int fill) {
	unsigned int count = 0, labels = 0;
	for (size_t i = 0; i < labelWidths.size(); i++) {
		if (i >= shown.size() || shown[i]) {
			count++;
			labels += labelWidths[i];
		}
	}
	const bool fits = labels <= fill;
	const unsigned int shared = fits ? fill - labels : fill;

	std::vector<TabSpan> spans;
	unsigned int x = 0, placed = 0;
	for (size_t i = 0; i < labelWidths.size(); i++) {
		TabSpan span = { x, 0 };
		if (i >= shown.size() || shown[i]) {
			span.width = fill == 0 ? labelWidths[i] + 2 * padding :
				(fits ? labelWidths[i] : 0) + shared / count +
				(placed < shared % count ? 1 : 0);
			placed++;
		}
		x += span.width;
		spans.push_back(span);
	}
	return spans;
}

// The tab a point so far in from the strip's left is on, or -1 for none.
inline int TabAt(const std::vector<TabSpan>& spans, unsigned int x) {
	for (size_t i = 0; i < spans.size(); i++)
		if (x >= spans[i].x && x < spans[i].x + spans[i].width)
			return (int)i;
	return -1;
}

}
