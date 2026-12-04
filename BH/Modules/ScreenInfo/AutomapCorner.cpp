#include "AutomapCorner.h"
#include <algorithm>

namespace {
	// The lines' right edge, in from the side of the room there is, and the top of
	// the first, down from the top of it.
	const int kTextRight = 10;
	const int kTextTop = 6;

	// The least a background is drawn from the sides of the room.
	const int kBackgroundEdge = 3;

	const int kCGuardLine = 16;

	// As D2GL draws them: the clock's digits end at 14, and the minimap's frame
	// starts at 18, is 5 in from the side of the screen, and is 3 wide.
	const int kClockBottom = 15;
	const int kMinimapTop = 18;
	const int kMinimapRight = 5;
	const int kMinimapFrame = 3;
}

namespace AutomapCorner {

HudBlock::Point PlaceOf(HudBlock::Size block, int padding, bool background, int screenWidth,
		const Neighbours& neighbours) {
	int roomTop = neighbours.clock ? kClockBottom : 0;
	int roomRight = screenWidth;
	if (neighbours.minimap) {
		if (neighbours.overMinimap) {
			roomTop = kMinimapTop;
			roomRight -= kMinimapRight;
		} else {
			roomTop = kMinimapTop + neighbours.minimapHeight + 2 * kMinimapFrame;
		}
	}
	if (neighbours.cGuard)
		roomTop += kCGuardLine;

	int right = roomRight - kTextRight + padding;
	int top = roomTop + kTextTop - padding;
	if (background) {
		right = (std::min)(right, roomRight - kBackgroundEdge);
		top = (std::max)(top, roomTop + kBackgroundEdge);
		// One panel under the other, so their right edges are one line.
		if (neighbours.minimap && !neighbours.overMinimap)
			right = screenWidth - kMinimapRight;
	}
	return { right - block.width, top };
}

}
