#pragma once

namespace Drawing {
	// Where D2GFX_DrawAutomapCell is told to draw a cell, and the first and last
	// line it is told to keep it inside.
	struct CellPlace {
		int y;
		int clipTop;
		int clipBottom;
	};

	// What to tell it for so many lines of a cell, from the one given, to be drawn
	// and no others, with the top of the whole cell at y. The renderers read the
	// same numbers differently:
	//
	// - D2Glide (0x9DF0) takes y as the line under the cell's last, and shows
	//   nothing above the line after the clip's first.
	// - D2Gdi (0x66F0) takes y as the cell's last line, and shows one line past the
	//   clip's last.
	inline CellPlace PlaceCell(int y, int height, int firstLine, int lines, bool glide) {
		const int first = y + firstLine, last = first + lines - 1;
		if (glide)
			return { y + height, first - 1, last };
		return { y + height - 1, first, last - 1 };
	}
};
