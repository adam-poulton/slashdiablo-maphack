#pragma once

#include <string>
#include "ItemPicture.h"

struct CellFile;

namespace Drawing {
	// The picture the game's inventory draws an item as, out of the game's own
	// archives.
	class ItemImage {
		private:
			std::string name;
			CellFile* cells;
			unsigned int xSize, ySize;

			ItemImage(const std::string& name, CellFile* cells, unsigned int xSize,
					unsigned int ySize) :
				name(name), cells(cells), xSize(xSize), ySize(ySize) {};

			static const ItemImage* Load(const ItemPicture& picture);

			void ForgetTextures() const;

		public:
			// The picture as it is drawn, or NULL where there is no such picture.
			// It is read the first time it is asked for and kept for good: all of
			// them together are under 1 MB. Call it from the draw thread in a
			// game, which is when the game has its color tables.
			static const ItemImage* Find(const ItemPicture& picture);

			// Has the next draw of every picture hand it to the renderer again.
			// Call it from the game's thread in the menus: the renderer drops its
			// textures between games, and a picture that still names one of them
			// takes the game down when it is next drawn.
			static void ForgetAllTextures();

			unsigned int GetXSize() const { return xSize; };
			unsigned int GetYSize() const { return ySize; };

			// Draws the picture with its top left corner at x and y, or only so
			// many of its lines from the one given.
			void Draw(int x, int y) const { Draw(x, y, 0, ySize); };
			void Draw(int x, int y, unsigned int firstLine, unsigned int lines) const;
	};
};
