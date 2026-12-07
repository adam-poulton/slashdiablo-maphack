#pragma once

#include <cstddef>
#include <cstring>
#include "Facing.h"

namespace Drawing {
namespace Sprite {
	// How many facings a .dc6 holds, or 0 for a file that is not one. A few of
	// the game's units are kept as these in place of a .dcc.
	inline unsigned int Dc6Directions(const uint8_t* file, size_t size) {
		const size_t headerSize = 0x18;
		uint32_t version, directions;
		if (!file || size < headerSize)
			return 0;
		memcpy(&version, file, sizeof(version));
		memcpy(&directions, file + 0x10, sizeof(directions));
		return version == 6 ? directions : 0;
	}

	// Reads one facing out of a .dc6. False for a file that is cut short, with
	// out left empty.
	inline bool DecodeDc6(const uint8_t* file, size_t size, unsigned int direction, Facing& out) {
		const size_t headerSize = 0x18, cellHeader = 0x20;
		const uint8_t lineEnd = 0x80, clearRun = 0x80;
		out = Facing();
		auto field = [file](size_t at) {
			uint32_t value;
			memcpy(&value, file + at, sizeof(value));
			return value;
		};
		if (direction >= Dc6Directions(file, size))
			return false;
		const uint32_t frameCount = field(0x14);
		if (frameCount == 0 || frameCount > MostFrames ||
				(size - headerSize) / sizeof(uint32_t) < (size_t)field(0x10) * frameCount)
			return false;

		struct Cell {
			Box box;
			const uint8_t* data;
			size_t length;
		};
		std::vector<Cell> cells(frameCount);
		Box box;
		for (uint32_t f = 0; f < frameCount; f++) {
			const size_t at = field(headerSize + ((size_t)direction * frameCount + f) * sizeof(uint32_t));
			if (at > size || size - at < cellHeader || size - at - cellHeader < field(at + 0x1C))
				return false;
			const int width = (int)field(at + 0x04), height = (int)field(at + 0x08);
			const int x = (int)field(at + 0x0C), y = (int)field(at + 0x10);
			if (width <= 0 || height <= 0 || width > MostSide || height > MostSide)
				return false;
			const bool bottomUp = field(at) != 0;
			cells[f].box = bottomUp ? Box(x, y, x + width - 1, y + height - 1) :
				Box(x, y - height + 1, x + width - 1, y);
			cells[f].data = file + at + cellHeader;
			cells[f].length = field(at + 0x1C);
			box.Include(cells[f].box);
		}
		if (box.Width() > MostSide || box.Height() > MostSide)
			return false;

		const int width = box.Width();
		out.frames.resize(frameCount);
		for (uint32_t f = 0; f < frameCount; f++) {
			const Cell& cell = cells[f];
			std::vector<uint8_t>& pixels = out.frames[f];
			pixels.assign((size_t)width * box.Height(), 0);
			// Its lines run from the last to the first.
			int x = 0, y = cell.box.Height() - 1;
			for (size_t i = 0; i < cell.length && y >= 0;) {
				const uint8_t run = cell.data[i++];
				if (run == lineEnd) {
					x = 0;
					y--;
				} else if (run & clearRun) {
					x += run & ~clearRun;
				} else {
					for (uint8_t n = 0; n < run && i < cell.length; n++, i++, x++) {
						if (x < cell.box.Width())
							pixels[(size_t)(cell.box.top - box.top + y) * width +
								(cell.box.left - box.left + x)] = cell.data[i];
					}
				}
			}
		}
		out.box = box;
		return true;
	}
}
}
