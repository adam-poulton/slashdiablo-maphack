#pragma once
#include <string>
#include <vector>
#include "../../Constants.h"
#include "../../Drawing/Hook.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"

// How an item comes out in a game under a filter, in two boxes that share an
// edge: on the left a patch of the automap, with the item's marker life size
// and its line running in from the bottom left as it does from a player
// standing there, and on the right its label as it lies on the ground. A label
// of several lines is stacked as the game stacks it, the first at the bottom,
// and the boxes grow to hold them.
//
// The simulator's board draws its items this way, and the item editors preview
// what is in hand in one.
class LookTile : public Drawing::Hook {
	public:
		struct Look {
			MapIconStyle marker;		// one that draws nothing for none
			std::string label;			// as the game writes it, colour codes and new lines and all
			TextColor color;			// what the label is in where it names no colour
			bool mapped;				// whether there is a map box, for what can have a marker

			Look() : color(White), mapped(true) { marker.icon = MapIcon::None; };
		};

		// How tall a look's boxes are: tall enough for the largest marker with the
		// next line clear of it, and a line taller for each line of the label past
		// the first.
		static unsigned int HeightOf(const Look& look);

		// How far down the boxes the top line of the label is drawn.
		static unsigned int LabelInset();

		// The look's lines from the top down, cut short to fit boxes so wide.
		static std::vector<std::string> Fit(const Look& look, int width);

		// Draws the map's box by itself, so tall: the marker life size, or a dash for
		// one that draws nothing. It is MapWidth() wide.
		static void DrawMap(int left, int top, int height, const MapIconStyle& marker,
			unsigned int edge);
		static int MapWidth();

		// Draws a look with its lines Fit() to width, with the boxes edged in edge.
		static void Draw(int left, int top, int width, const Look& look,
			const std::vector<std::string>& lines, unsigned int edge);

		LookTile(Drawing::HookGroup* group);

		void SetLook(const Look& shown);

		unsigned int GetXSize() { return xSize; };
		unsigned int GetYSize() { return HeightOf(look); };
		unsigned int GetNaturalXSize() { return 0; };
		unsigned int GetNaturalYSize() { return HeightOf(look); };
		unsigned int GetTextInset() { return LabelInset(); };
		void Resize(unsigned int width, unsigned int height);

		void OnDraw();

	private:
		Look look;
		std::vector<std::string> lines;		// cut to the width they were last fitted to
		unsigned int xSize;
		unsigned int fittedTo;
};
