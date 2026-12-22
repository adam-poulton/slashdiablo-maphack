#pragma once

namespace Drawing {
	// The marks BH's controls carry: the cross that closes, the arrow that says a
	// list will open, the tick in a box. Drawn from boxes and lines rather than
	// from a font or a file: the game's fonts have no funnel or chevron in them,
	// a letter standing in for a mark reads as a typo beside one that is drawn,
	// and a mark worked out from the square it is drawn in keeps its shape at
	// whatever size the control beside it turns out to be.
	namespace Icons {
		enum Kind {
			Close,			// two strokes, corner to corner
			Filter,			// three bars narrowing downwards
			ChevronDown,
			ChevronUp,
			ChevronRight,
			Plus,
			Minus,
			Check,
			Search,
			Grip,			// dots stacked into a corner that can be dragged
			Handle,			// two columns of dots, ahead of a row that can be carried
			Warning,		// a filled triangle with an exclamation mark cut out of it
			Lock			// a closed padlock with a keyhole cut out of it
		};

		// Draws a mark in the square of the given side whose top left is at x
		// and y, in a colour of the palette.
		void Draw(Kind kind, unsigned int x, unsigned int y, unsigned int side, int color);
	}
}
