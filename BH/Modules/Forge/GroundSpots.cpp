#include "GroundSpots.h"
#include <algorithm>

namespace GroundSpots {
	Ground Lay(const std::vector<Room>& items, int width, int clearX, int clearY) {
		Ground ground;
		size_t from = 0;
		while (from < items.size()) {
			int across = 0, above = 0, below = 0;
			size_t to = from;
			for (; to < items.size(); to++) {
				const int wider = across + (to > from ? clearX : 0) + items[to].left + items[to].right;
				if (to > from && wider > width)
					break;
				across = wider;
				above = (std::max)(above, items[to].above);
				below = (std::max)(below, items[to].below);
			}
			if (from > 0)
				ground.height += clearY;
			ground.rows.push_back(ground.height);
			int x = -across / 2;
			for (; from < to; from++) {
				ground.spots.push_back({ x + items[from].left, ground.height + above });
				x += items[from].left + items[from].right + clearX;
			}
			ground.height += above + below;
		}
		return ground;
	}

	int Within(int at, int first, int last, int most) {
		const int furthest = (std::max)(-first, last);
		return furthest <= most ? at : at * most / furthest;
	}
}
