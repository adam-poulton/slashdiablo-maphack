#pragma once

#include <cstddef>
#include "Facing.h"

namespace Drawing {
namespace Sprite {
	// How many facings a .dcc holds, or 0 for a file that is not one.
	unsigned int DccDirections(const uint8_t* file, size_t size);

	// Reads one facing out of a .dcc as it is held in the game's archives. False
	// for a file that is cut short or says something no .dcc can, with out left
	// empty.
	bool DecodeDcc(const uint8_t* file, size_t size, unsigned int direction, Facing& out);
}
}
