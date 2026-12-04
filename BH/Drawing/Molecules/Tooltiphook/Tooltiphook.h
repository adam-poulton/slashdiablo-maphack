#pragma once

#include <string>
#include <vector>
#include "TooltipLine.h"
#include "../../Hook.h"
#include "../../Atoms/ItemImage/ItemImage.h"
#include "../../Atoms/Texthook/Texthook.h"

namespace Drawing {
	// A bordered panel that describes something the way the game describes an
	// item: lines of text centred inside a border sized to hold them, and over
	// them a picture of it where there is one and the screen has the height.
	//
	// It knows nothing about what it is describing. Callers hand it lines and a
	// rectangle to sit beside; it wraps those lines to its maximum width, sizes
	// itself to whatever it ends up holding, and picks a side that keeps it on
	// screen. So anything that can be reduced to lines of text can be shown with
	// it, and how a thing is described stays separate from how it is drawn.
	//
	// Give it a visibility rather than a group: a tooltip needs to sit wherever
	// there is room for it, including outside the window that raised it, which a
	// group's coordinate space cannot express.
	//
	// SetLines(), SetMaxWidth() and SetFont() measure text with the game's font
	// routines, so call them from the draw thread (a module's OnDraw).
	class Tooltiphook : public Hook {
		private:
			std::vector<TooltipLine> source;		// as supplied
			std::vector<TooltipLine> wrapped;		// broken to fit maxWidth
			const ItemImage* image;					// NULL for none
			bool imageShown;						// whether the screen has room for it
			unsigned int textWidth, textHeight;		// of the wrapped lines
			unsigned int xSize, ySize;				// sized to what is shown
			unsigned int font;
			unsigned int maxWidth;
			int fill;

			// Rewraps the source lines and resizes to fit them. Assumes the lock
			// is already held.
			void Rebuild();
			void WrapLine(const TooltipLine& line);

			// Sizes the panel to its lines, and to the picture where the two fit
			// the screen together. Assumes the lock is already held.
			void FitToScreen();

		public:
			Tooltiphook(HookVisibility visibility, unsigned int x, unsigned int y);

			unsigned int GetXSize() { return xSize; };
			unsigned int GetYSize() { return ySize; };

			unsigned int GetFont() { return font; };
			void SetFont(unsigned int newFont);

			// Longest line the panel will draw before wrapping. The panel itself
			// comes out wider than this by its padding.
			unsigned int GetMaxWidth() { return maxWidth; };
			void SetMaxWidth(unsigned int newMaxWidth);

			// What the panel is filled with, one of Tokens::Fill: Raised unless
			// said otherwise, and Base for an item's description, which is black
			// as the game's own is.
			int GetFill() { return fill; };
			void SetFill(int newFill);

			bool IsEmpty() { return wrapped.empty(); };
			void SetLines(const std::vector<TooltipLine>& newLines,
				const ItemImage* newImage = NULL);
			void Clear();

			// Puts the panel alongside the given rectangle, on whichever side
			// there is room for it, and pulls it back on screen if it would hang
			// off an edge. Call it after SetLines(), since where the panel fits
			// depends on how big it turned out.
			void PlaceBeside(unsigned int x, unsigned int y,
				unsigned int width, unsigned int height);

			// Puts the panel over the given rectangle, under it when there is no
			// room over, and lines it up with its left edge. For describing one
			// line of a list rather than the list itself: beside would put the
			// panel a long way from the line that raised it. Call it after
			// SetLines(), for the same reason as PlaceBeside().
			void PlaceAbove(unsigned int x, unsigned int y,
				unsigned int width, unsigned int height);

			void OnDraw();

			// Draws the panel where it was last placed, whether or not it is
			// active. For an overlay that shows a tooltip over itself: the hook
			// is kept switched off so the screen's pass does not draw it again,
			// under the overlay.
			void Paint();
	};
};
