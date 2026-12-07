#include "SpriteSheet.h"
#include <algorithm>
#include <cstring>
#include "Dc6.h"
#include "Dcc.h"

namespace Drawing {
namespace Sprite {

namespace {

// The renderers that draw from textures take a cell no larger than this.
const int MostCellSide = 256;

const size_t FileHeaderSize = 0x18, CellHeaderSize = 0x20;
const uint8_t CellEnd = 0xEE;			// three of them follow a cell's pixels
const uint8_t LineEnd = 0x80;
const uint8_t ClearRun = 0x80;			// with how many clear pixels, in the low bits
const int MostRun = 0x7F;

const char* const Modes[] = { "NU", "WL" };

// Towards the viewer and to the left, as the game's own pictures of its
// monsters are.
const unsigned int ShownFacing = 0;

void PutField(std::vector<uint8_t>& bytes, size_t at, uint32_t value) {
	memcpy(&bytes[at], &value, sizeof(value));
}

// A rectangle of pixels as a cell of a .dc6: its lines from the last to the
// first, each as runs of clear pixels and runs of colours.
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

// The part of a canvas that has anything in it.
Box Painted(const std::vector<uint8_t>& canvas, int width, int height) {
	Box painted;
	for (int y = 0; y < height; y++) {
		const uint8_t* line = &canvas[(size_t)y * width];
		for (int x = 0; x < width; x++) {
			if (line[x])
				painted.Include(Box(x, y, x, y));
		}
	}
	return painted;
}

// Cuts what is on a canvas into cells and adds them to a frame.
void AddPieces(const std::vector<uint8_t>& canvas, const Box& box, unsigned int drawMode,
		std::vector<std::vector<uint8_t>>& cells, std::vector<Piece>& pieces) {
	const int width = box.Width();
	const Box painted = Painted(canvas, width, box.Height());
	if (painted.Empty())
		return;
	for (int top = painted.top; top <= painted.bottom; top += MostCellSide) {
		for (int left = painted.left; left <= painted.right; left += MostCellSide) {
			const int cellWidth = (std::min)(MostCellSide, painted.right - left + 1);
			const int cellHeight = (std::min)(MostCellSide, painted.bottom - top + 1);
			Piece piece;
			piece.cell = (unsigned int)cells.size();
			piece.x = box.left + left;
			piece.y = box.top + top;
			piece.width = (unsigned int)cellWidth;
			piece.height = (unsigned int)cellHeight;
			piece.drawMode = drawMode;
			pieces.push_back(piece);
			cells.push_back(EncodeCell(&canvas[(size_t)top * width + left], (size_t)width,
				cellWidth, cellHeight));
		}
	}
}

bool BuildMode(const Look& look, const char* mode, const FileReader& read, Sheet& out) {
	const std::string folder = "data\\global\\monsters\\" + look.token + "\\";
	std::vector<uint8_t> file;
	Cof cof;
	if (!read(folder + "COF\\" + look.token + mode + look.weaponClass + ".cof", file) ||
			!ParseCof(file.data(), file.size(), cof))
		return false;
	const unsigned int direction = ShownFacing < cof.directions ? ShownFacing : 0;

	uint8_t shift[256];
	const bool shifted = look.paletteShift >= 0 && read(folder + "COF\\palshift.dat", file) &&
		file.size() >= ((size_t)look.paletteShift + 1) * sizeof(shift);
	if (shifted)
		memcpy(shift, &file[(size_t)look.paletteShift * sizeof(shift)], sizeof(shift));

	std::vector<Facing> layers(cof.layers.size());
	Box box;
	for (size_t i = 0; i < cof.layers.size(); i++) {
		const CofLayer& layer = cof.layers[i];
		const std::string& variant = look.variants[layer.component];
		if (variant.empty())
			continue;
		const std::string part = ComponentNames[layer.component];
		const std::string name = folder + part + "\\" + look.token + part + variant + mode +
			layer.weaponClass;
		bool decoded = false;
		if (read(name + ".dcc", file)) {
			const unsigned int facing = direction < DccDirections(file.data(), file.size()) ?
				direction : 0;
			decoded = DecodeDcc(file.data(), file.size(), facing, layers[i]);
		} else if (read(name + ".dc6", file)) {
			const unsigned int facing = direction < Dc6Directions(file.data(), file.size()) ?
				direction : 0;
			decoded = DecodeDc6(file.data(), file.size(), facing, layers[i]);
		}
		if (decoded)
			box.Include(layers[i].box);
	}
	if (box.Empty())
		return false;

	const int width = box.Width(), height = box.Height();
	std::vector<std::vector<uint8_t>> cells;
	std::vector<uint8_t> canvas((size_t)width * height, 0);
	out = Sheet();
	for (unsigned int frame = 0; frame < cof.frames; frame++) {
		std::vector<Piece> pieces;
		auto flush = [&](unsigned int drawMode) {
			AddPieces(canvas, box, drawMode, cells, pieces);
			std::fill(canvas.begin(), canvas.end(), (uint8_t)0);
		};
		for (unsigned int index : cof.DrawOrder(direction, frame)) {
			const Facing& layer = layers[index];
			if (frame >= layer.frames.size())
				continue;
			// A blended layer is a cell of its own, over what was under it.
			const bool blended = cof.layers[index].blended;
			if (blended)
				flush(DrawModeNormal);
			const std::vector<uint8_t>& pixels = layer.frames[frame];
			const int layerWidth = layer.box.Width();
			for (int y = 0; y < layer.box.Height(); y++) {
				const uint8_t* from = &pixels[(size_t)y * layerWidth];
				uint8_t* to = &canvas[(size_t)(layer.box.top - box.top + y) * width +
					(layer.box.left - box.left)];
				for (int x = 0; x < layerWidth; x++) {
					if (from[x])
						to[x] = shifted ? shift[from[x]] : from[x];
				}
			}
			if (blended)
				flush(cof.layers[index].drawMode);
		}
		flush(DrawModeNormal);
		out.frames.push_back(pieces);
	}
	if (cells.empty())
		return false;

	size_t at = FileHeaderSize + cells.size() * sizeof(uint32_t);
	out.cells.assign(at, 0);
	PutField(out.cells, 0x00, 6);			// version
	PutField(out.cells, 0x04, 1);			// as held in a file
	PutField(out.cells, 0x0C, 0xEEEEEEEE);
	PutField(out.cells, 0x10, 1);			// facings
	PutField(out.cells, 0x14, (uint32_t)cells.size());
	for (size_t i = 0; i < cells.size(); i++) {
		PutField(out.cells, FileHeaderSize + i * sizeof(uint32_t), (uint32_t)at);
		at += cells[i].size();
	}
	for (std::vector<uint8_t>& cell : cells) {
		const size_t start = out.cells.size();
		out.cells.insert(out.cells.end(), cell.begin(), cell.end());
		PutField(out.cells, start + 0x18, (uint32_t)(start + cell.size()));	// the next cell
	}
	for (const std::vector<Piece>& pieces : out.frames) {
		for (const Piece& piece : pieces)
			out.box.Include(Box(piece.x, piece.y, piece.x + (int)piece.width - 1,
				piece.y + (int)piece.height - 1));
	}
	out.speed = cof.speed;
	return true;
}

}	// namespace

bool BuildSheet(const Look& look, const FileReader& read, Sheet& out) {
	for (const char* mode : Modes) {
		if (BuildMode(look, mode, read, out))
			return true;
	}
	out = Sheet();
	return false;
}

}
}
