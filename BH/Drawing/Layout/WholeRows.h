#pragma once
#include <vector>

/*
 * Nothing BH draws can be clipped, so what is partly covered is shown as the rows
 * of it that are whole.
 */
namespace Drawing {

// How many rows, counted from the top, are whole within a room.
inline unsigned int WholeRows(const std::vector<unsigned int>& heights, int room) {
	unsigned int count = 0;
	for (unsigned int height : heights) {
		room -= (int)height;
		if (room < 0)
			break;
		count++;
	}
	return count;
}

}