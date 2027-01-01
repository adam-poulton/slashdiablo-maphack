#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>
#include "Facing.h"

namespace Drawing {
namespace Sprite {
	// The renderers that draw from textures take a cell no larger than this.
	const int MostCellSide = 256;

	// A rectangle of pixels as a cell of a .dc6, 0 for a pixel that is clear. Each
	// line starts stride bytes after the one over it.
	std::vector<uint8_t> EncodeCell(const uint8_t* pixels, size_t stride, int width, int height);

	// The least box that holds every pixel of a frame that is not clear, about the same
	// point as the facing's own, or an empty one where they all are.
	Box InkOf(const Facing& facing, size_t frame);

	// A .dc6 of one facing, with the cells given as its frames in order.
	std::vector<uint8_t> PackCells(const std::vector<std::vector<uint8_t>>& cells);
}
}
