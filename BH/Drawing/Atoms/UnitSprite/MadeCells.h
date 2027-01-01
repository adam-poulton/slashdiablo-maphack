#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "Facing.h"

struct CellFile;

namespace Drawing {
	// Cells put together by BH, as PackCells() has them, in the game's hands to be
	// drawn. Built and drawn on the draw thread in a game, which is when the game
	// has its palette.
	class MadeCells {
		private:
			CellFile* cells;

			MadeCells(const MadeCells&);
			MadeCells& operator=(const MadeCells&);

			void ForgetTextures() const;

		public:
			explicit MadeCells(const std::vector<uint8_t>& file);
			~MadeCells();

			// Draws a cell so many lines tall with its top left corner at x and y,
			// and nothing of it outside the box, whose sides are pixels inside it.
			void Draw(unsigned int cell, int x, int y, unsigned int height,
				const Sprite::Box& within, unsigned int drawMode) const;

			// Has the next draw of every cell there is hand it to the renderer
			// again. Call it from the game's thread in the menus, as for the item
			// pictures: the renderer drops its textures between games.
			static void ForgetAllTextures();
	};

	// Reads a file out of the game's archives by its path. False where there is no
	// such file.
	bool ReadArchive(const std::string& path, std::vector<uint8_t>& bytes);
};
