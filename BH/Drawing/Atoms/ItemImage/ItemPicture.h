#pragma once

#include <string>

namespace Drawing {
	// What the game's inventory draws an item as.
	struct ItemPicture {
		std::string file;	// "invcap", and empty for an item with no picture

		// Which of the game's item color tables the picture is colored by, and
		// which of the colors in it. A color of -1 leaves the picture as it is.
		int table;
		int color;

		ItemPicture() : table(0), color(-1) {};
		ItemPicture(const std::string& file, int table = 0, int color = -1) :
			file(file), table(table), color(color) {};
	};
};
