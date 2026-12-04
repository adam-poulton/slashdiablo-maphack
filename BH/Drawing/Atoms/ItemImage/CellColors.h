#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Drawing {
	// Puts every pixel of a .dc6 through a table of 256 colors. Only for a file
	// ReadCellSize has taken.
	inline void ColorCells(uint8_t* file, const uint8_t* colors) {
		const size_t fileHeader = 0x18, cellHeader = 0x20;
		const uint8_t skip = 0x80;	// set on a run of clear pixels and on a line's end
		auto field = [file](size_t at) {
			uint32_t value;
			memcpy(&value, file + at, sizeof(value));
			return value;
		};

		const size_t cells = (size_t)field(0x10) * field(0x14);
		for (size_t i = 0; i < cells; i++) {
			const size_t cell = field(fileHeader + i * sizeof(uint32_t));
			uint8_t* at = file + cell + cellHeader;
			uint8_t* const end = at + field(cell + 0x1C);
			while (at < end) {
				const uint8_t run = *at++;
				if (run & skip)
					continue;
				for (uint8_t n = 0; n < run && at < end; n++, at++)
					*at = colors[*at];
			}
		}
	}
};
