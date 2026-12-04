#pragma once

#include <functional>

namespace Drawing {
	// Which part of a box's text is on screen, for text longer than its box.
	//
	// The game's fonts are proportional, so how much fits is measured and not
	// counted: `width(from, length)` is how wide `length` characters from `from`
	// are drawn, in pixels, and `room` is how much of that the box has.
	typedef std::function<unsigned int(unsigned int from, unsigned int length)> RunWidth;

	// How many of the characters from `from` fit, in text `length` long.
	//
	// Looks at twice as many each time until they stop fitting, so a long text
	// takes few measurements and none much wider than the box.
	inline unsigned int ShownLength(unsigned int length, unsigned int from, unsigned int room,
			const RunWidth& width) {
		const unsigned int left = from < length ? length - from : 0;
		unsigned int fits = 0, over = left + 1;
		for (unsigned int tried = 16; fits < left && over > left; tried *= 2) {
			const unsigned int count = tried < left ? tried : left;
			if (width(from, count) <= room)
				fits = count;
			else
				over = count;
		}
		while (over - fits > 1) {
			const unsigned int count = fits + (over - fits) / 2;
			if (width(from, count) <= room)
				fits = count;
			else
				over = count;
		}
		return fits;
	}

	// The first character shown, for the caret to be in view after `caret`
	// characters: `from`, the one shown first until now, moved no further than it
	// takes. Text is brought back from the left where the rest leaves room for it.
	inline unsigned int FirstShown(unsigned int length, unsigned int from, unsigned int caret,
			unsigned int room, const RunWidth& width) {
		if (caret > length)
			caret = length;
		if (from > caret)
			from = caret;
		if (width(from, caret - from) > room) {
			from = caret;
			while (from > 0 && width(from - 1, caret - from + 1) <= room)
				from--;
		}
		while (from > 0 && width(from - 1, length - from + 1) <= room)
			from--;
		return from;
	}
}
