#pragma once
#include "../Tracking/HudBlock.h"

// Where the automap's lines go in the top right corner of the screen, which
// they share with whatever else is drawn there.
namespace AutomapCorner {
	struct Neighbours {
		bool cGuard = false;		// cGuard's line of text
		bool clock = false;			// D2GL's clock
		bool minimap = false;		// D2GL's minimap
		bool overMinimap = false;	// the lines go over the minimap, and not under it
		int minimapHeight = 0;
	};

	// The top left corner of the lines' block, whose padding is only kept on the
	// screen where there is a background to be seen in it.
	HudBlock::Point PlaceOf(HudBlock::Size block, int padding, bool background,
		int screenWidth, const Neighbours& neighbours);
}
