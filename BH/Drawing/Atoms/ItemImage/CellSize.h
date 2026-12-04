#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace Drawing {
	// The size of the first cell of a .dc6 as it is held in a file, or false where
	// the file is not one the game would take: D2CMP ends the game over a wrong
	// version or a missing flag, and follows the cell's offset wherever it goes.
	inline bool ReadCellSize(const uint8_t* file, size_t size, unsigned int& width,
			unsigned int& height) {
		const size_t fileHeader = 0x18, cellHeader = 0x20;
		const uint32_t version = 6, serialized = 1, initialized = 2;
		auto field = [file](size_t at) {
			uint32_t value;
			memcpy(&value, file + at, sizeof(value));
			return value;
		};
		if (!file || size < fileHeader + sizeof(uint32_t))
			return false;
		if (field(0x00) != version || (field(0x04) & (serialized | initialized)) != serialized)
			return false;

		// Every cell's offset is followed, not only the first's.
		const uint64_t cells = (uint64_t)field(0x10) * field(0x14);
		if (cells == 0 || cells > (size - fileHeader) / sizeof(uint32_t))
			return false;
		for (size_t i = 0; i < (size_t)cells; i++) {
			const size_t cell = field(fileHeader + i * sizeof(uint32_t));
			if (cell > size || size - cell < cellHeader ||
					size - cell - cellHeader < field(cell + 0x1C))
				return false;
		}

		const size_t first = field(fileHeader);
		width = field(first + 0x04);
		height = field(first + 0x08);
		return width > 0 && height > 0;
	}
};
