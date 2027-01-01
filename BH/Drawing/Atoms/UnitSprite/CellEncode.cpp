#include "CellEncode.h"
#include <cstring>

namespace Drawing {
namespace Sprite {

namespace {

const size_t FileHeaderSize = 0x18, CellHeaderSize = 0x20;
const uint8_t CellEnd = 0xEE;			// three of them follow a cell's pixels
const uint8_t LineEnd = 0x80;
const uint8_t ClearRun = 0x80;			// with how many clear pixels, in the low bits
const int MostRun = 0x7F;

void PutField(std::vector<uint8_t>& bytes, size_t at, uint32_t value) {
	memcpy(&bytes[at], &value, sizeof(value));
}

}	// namespace

// Its lines are held from the last to the first, each as runs of clear pixels and
// runs of colours.
std::vector<uint8_t> EncodeCell(const uint8_t* pixels, size_t stride, int width, int height) {
	std::vector<uint8_t> cell(CellHeaderSize, 0);
	for (int y = height - 1; y >= 0; y--) {
		const uint8_t* line = pixels + (size_t)y * stride;
		int last = width;
		while (last > 0 && line[last - 1] == 0)
			last--;
		int x = 0;
		while (x < last) {
			int run = 0;
			while (x + run < last && line[x + run] == 0 && run < MostRun)
				run++;
			if (run > 0) {
				cell.push_back((uint8_t)(ClearRun | run));
				x += run;
				continue;
			}
			while (x + run < last && line[x + run] != 0 && run < MostRun)
				run++;
			cell.push_back((uint8_t)run);
			cell.insert(cell.end(), line + x, line + x + run);
			x += run;
		}
		cell.push_back(LineEnd);
	}
	PutField(cell, 0x04, (uint32_t)width);
	PutField(cell, 0x08, (uint32_t)height);
	PutField(cell, 0x1C, (uint32_t)(cell.size() - CellHeaderSize));
	cell.insert(cell.end(), 3, CellEnd);
	return cell;
}

Box InkOf(const Facing& facing, size_t frame) {
	const int width = facing.box.Width();
	Box ink;
	for (size_t i = 0; i < facing.frames[frame].size(); i++) {
		const int x = facing.box.left + (int)i % width, y = facing.box.top + (int)i / width;
		if (facing.frames[frame][i])
			ink.Include(Box(x, y, x, y));
	}
	return ink;
}

std::vector<uint8_t> PackCells(const std::vector<std::vector<uint8_t>>& cells) {
	size_t at = FileHeaderSize + cells.size() * sizeof(uint32_t);
	std::vector<uint8_t> file(at, 0);
	PutField(file, 0x00, 6);			// version
	PutField(file, 0x04, 1);			// as held in a file
	PutField(file, 0x0C, 0xEEEEEEEE);
	PutField(file, 0x10, 1);			// facings
	PutField(file, 0x14, (uint32_t)cells.size());
	for (size_t i = 0; i < cells.size(); i++) {
		PutField(file, FileHeaderSize + i * sizeof(uint32_t), (uint32_t)at);
		at += cells[i].size();
	}
	for (const std::vector<uint8_t>& cell : cells) {
		const size_t start = file.size();
		file.insert(file.end(), cell.begin(), cell.end());
		PutField(file, start + 0x18, (uint32_t)(start + cell.size()));	// the next cell
	}
	return file;
}

}
}
