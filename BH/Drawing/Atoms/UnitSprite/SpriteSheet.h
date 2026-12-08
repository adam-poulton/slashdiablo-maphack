#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>
#include "Cof.h"
#include "Facing.h"

namespace Drawing {
namespace Sprite {
	// The game's plain way of drawing a cell, with nothing seen through it.
	const unsigned int DrawModeNormal = 5;

	// What the tables say a unit is drawn from.
	struct Look {
		std::string token;						// names its folder and its files
		std::string weaponClass;				// names its .cof
		std::string variants[ComponentCount];	// which of each part it wears, empty for none
		int paletteShift;						// row of its palshift.dat, or -1 for none

		Look() : paletteShift(-1) {};
	};

	// Reads a file out of the game's archives by its path. False where there is
	// no such file.
	typedef std::function<bool(const std::string& path, std::vector<uint8_t>& bytes)> FileReader;

	// One cell of a sheet: where its top left corner goes from the unit's feet,
	// and how it is drawn.
	struct Piece {
		unsigned int cell;
		int x, y;
		unsigned int width, height;
		unsigned int drawMode;
	};

	// One animation of a unit seen from the front and the left, as a .dc6 the
	// game can be handed and the cells of it each frame is drawn from, back to
	// front. A frame is one cell where nothing in it is drawn blended, and is cut
	// into more where it is, or where it is larger than the renderers take.
	struct Sheet {
		std::vector<uint8_t> cells;
		std::vector<std::vector<Piece>> frames;
		Box box;				// what every frame fits in, about the unit's feet
		unsigned int speed;		// 256ths of a frame, 25 times a second

		Sheet() : speed(0) {};
	};

	// The sheet of a unit standing, or walking where it has no way of standing.
	// False where neither can be read.
	bool BuildSheet(const Look& look, const FileReader& read, Sheet& out);
}
}
