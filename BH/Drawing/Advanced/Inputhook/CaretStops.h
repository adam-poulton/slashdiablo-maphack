#pragma once

#include <vector>

namespace Drawing {
	// The caret stop a click lands on, as a count of characters from the start of
	// the text.
	//
	// `stops[i]` is how far along the text, in pixels, the caret sits after i
	// characters: stops[0] is the start of the text and no stop is left of the one
	// before it. `x` is measured from the same origin, and may be left of the
	// first stop or right of the last.
	//
	// Each character is split down its middle, so a click on its left half puts
	// the caret before it and one on its right half after it. The nearest stop is
	// what a click means; the stop to the left of the click would make the caret
	// impossible to place after a character without clicking on the next one.
	inline unsigned int NearestCaretStop(const std::vector<int>& stops, int x) {
		unsigned int nearest = 0;
		for (unsigned int i = 1; i < stops.size(); i++) {
			if (2 * x < stops[i - 1] + stops[i])
				break;
			nearest = i;
		}
		return nearest;
	}
}
