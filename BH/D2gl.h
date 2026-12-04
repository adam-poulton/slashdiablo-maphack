#pragma once

// D2GL, the wrapper the game is drawn through under Glide, as far as what it
// draws of its own gets in the way of what BH does. Every answer is no where the
// game is drawn by anything else.
namespace D2gl {
	bool DrawsHdText();

	// Whether a minimap stands in the top right corner while the automap is
	// closed. While this is on, D2GL draws the automap's pass in its own way
	// even with the automap open: text in any font but the smallest is put in a
	// font and a place of D2GL's choosing, whatever was asked for.
	bool HasMinimap();

	struct Minimap {
		bool textOver;	// the automap's lines go over it, and not under it
		int height;		// of the map itself, within its frame
	};

	// How the minimap is set up, from D2GL's own file, which D2GL writes as soon
	// as any of it is changed. Read again at most once a second.
	Minimap MinimapSetup();
}
