#include "Dcc.h"
#include <algorithm>
#include <cstring>

namespace Drawing {
namespace Sprite {

namespace {

const uint8_t Signature = 0x74;
const size_t HeaderSize = 15;

// How many bits a field takes, by the code a facing's header gives for it.
const unsigned int FieldBits[16] = { 0, 1, 2, 4, 6, 8, 10, 12, 14, 16, 20, 24, 26, 28, 30, 32 };

// Bits from a run of bytes, the low bit of each byte first. Reading past the
// end gives zeros and is remembered.
class Bits {
	private:
		const uint8_t* data;
		size_t at, end;
		bool overrun;

	public:
		Bits() : data(NULL), at(0), end(0), overrun(false) {};
		Bits(const uint8_t* data, size_t firstBit, size_t endBit) :
			data(data), at(firstBit), end(endBit), overrun(false) {};

		uint32_t Read(unsigned int count) {
			uint32_t value = 0;
			for (unsigned int i = 0; i < count; i++) {
				if (at >= end) {
					overrun = true;
					return value;
				}
				value |= (uint32_t)((data[at >> 3] >> (at & 7)) & 1) << i;
				at++;
			}
			return value;
		};

		int32_t ReadSigned(unsigned int count) {
			if (count == 0)
				return 0;
			uint32_t value = Read(count);
			if (count < 32 && (value & (1u << (count - 1))))
				value |= ~0u << count;
			return (int32_t)value;
		};

		// The next so many bits as a run of their own, which are then passed over.
		Bits Take(size_t count) {
			size_t stop = (count > end - at) ? end : at + count;
			if (count > end - at)
				overrun = true;
			Bits run(data, at, stop);
			at = stop;
			return run;
		};

		void SkipBytes(size_t count) {
			at = ((at + 7) & ~(size_t)7) + count * 8;
			if (at > end) {
				at = end;
				overrun = true;
			}
		};

		size_t Position() const { return at; };
		bool Overrun() const { return overrun; };
};

struct FrameHeader {
	Box box;
	uint32_t optionalBytes;
};

// How a length is cut into cells four pixels long: all of it in one, or four to
// a cell with what is left over in the last.
std::vector<int> BufferCells(int length) {
	int count = 1 + (length - 1) / 4;
	std::vector<int> cells((size_t)count, 4);
	cells[(size_t)count - 1] = length - 4 * (count - 1);
	return cells;
}

// How a frame's length is cut where it lies across the facing's cells: its
// first cell runs up to the next of their edges, and a last pixel left over
// goes into the cell ahead of it.
std::vector<int> FrameCells(int length, int offset) {
	int first = 4 - (offset % 4);
	if (length - first <= 1)
		return std::vector<int>(1, length);
	int rest = length - first - 1;
	int count = 2 + rest / 4;
	if (rest % 4 == 0)
		count--;
	std::vector<int> cells((size_t)count, 4);
	cells[0] = first;
	cells[(size_t)count - 1] = length - first - 4 * (count - 2);
	return cells;
}

// The four colours a cell is painted from, and the frame cell they are for.
struct PixelEntry {
	uint8_t value[4];
	unsigned int frame;
	unsigned int frameCell;
};

struct CellPlace {
	int x, y, width, height;
	CellPlace() : x(0), y(0), width(-1), height(-1) {};
};

const unsigned int BitCount[16] = { 0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4 };

}	// namespace

unsigned int DccDirections(const uint8_t* file, size_t size) {
	if (!file || size < HeaderSize || file[0] != Signature)
		return 0;
	return file[2];
}

bool DecodeDcc(const uint8_t* file, size_t size, unsigned int direction, Facing& out) {
	out = Facing();
	unsigned int directions = DccDirections(file, size);
	if (direction >= directions)
		return false;

	uint32_t frameCount, start;
	memcpy(&frameCount, file + 3, sizeof(frameCount));
	if (frameCount == 0 || frameCount > MostFrames)
		return false;
	if (size < HeaderSize + (size_t)directions * sizeof(uint32_t))
		return false;
	memcpy(&start, file + HeaderSize + direction * sizeof(uint32_t), sizeof(start));
	if (start >= size)
		return false;

	Bits bits(file, (size_t)start * 8, size * 8);
	bits.Read(32);		// the size the facing comes to once it is read out
	bool hasRawPixels = bits.Read(1) != 0;
	bool hasEqualCells = bits.Read(1) != 0;
	unsigned int variableBits = FieldBits[bits.Read(4)];
	unsigned int widthBits = FieldBits[bits.Read(4)];
	unsigned int heightBits = FieldBits[bits.Read(4)];
	unsigned int xBits = FieldBits[bits.Read(4)];
	unsigned int yBits = FieldBits[bits.Read(4)];
	unsigned int optionalBits = FieldBits[bits.Read(4)];
	unsigned int codedBits = FieldBits[bits.Read(4)];

	std::vector<FrameHeader> headers(frameCount);
	Box box;
	size_t optionalBytes = 0;
	for (FrameHeader& header : headers) {
		bits.Read(variableBits);
		int width = (int)bits.Read(widthBits);
		int height = (int)bits.Read(heightBits);
		int x = bits.ReadSigned(xBits);
		int y = bits.ReadSigned(yBits);
		header.optionalBytes = bits.Read(optionalBits);
		bits.Read(codedBits);
		bool bottomUp = bits.Read(1) != 0;
		if (width <= 0 || height <= 0 || width > MostSide || height > MostSide)
			return false;
		header.box = bottomUp ? Box(x, y, x + width - 1, y + height - 1) :
			Box(x, y - height + 1, x + width - 1, y);
		box.Include(header.box);
		optionalBytes += header.optionalBytes;
	}
	if (bits.Overrun() || box.Width() > MostSide || box.Height() > MostSide)
		return false;
	if (optionalBytes > 0)
		bits.SkipBytes(optionalBytes);

	uint32_t equalCellsSize = hasEqualCells ? bits.Read(20) : 0;
	uint32_t pixelMaskSize = bits.Read(20);
	uint32_t encodingSize = hasRawPixels ? bits.Read(20) : 0;
	uint32_t rawPixelsSize = hasRawPixels ? bits.Read(20) : 0;

	// The palette entries the facing uses, which its pixels are numbered among.
	uint8_t palette[256];
	unsigned int paletteSize = 0;
	for (unsigned int i = 0; i < 256; i++) {
		if (bits.Read(1))
			palette[paletteSize++] = (uint8_t)i;
	}
	for (unsigned int i = paletteSize; i < 256; i++)
		palette[i] = 0;

	Bits equalCells = bits.Take(equalCellsSize);
	Bits pixelMasks = bits.Take(pixelMaskSize);
	Bits encodings = bits.Take(encodingSize);
	Bits rawPixels = bits.Take(rawPixelsSize);
	Bits codes = bits.Take(size * 8 - bits.Position());
	if (bits.Overrun())
		return false;

	const std::vector<int> columns = BufferCells(box.Width());
	const std::vector<int> rows = BufferCells(box.Height());
	const size_t bufferCells = columns.size() * rows.size();

	// First the colours of every cell of every frame, in the order the frames
	// are painted.
	std::vector<PixelEntry> entries;
	std::vector<int> lastEntry(bufferCells, -1);
	for (unsigned int f = 0; f < frameCount; f++) {
		const Box& frame = headers[f].box;
		const int offsetX = frame.left - box.left, offsetY = frame.top - box.top;
		const size_t cellsWide = FrameCells(frame.Width(), offsetX).size();
		const size_t cellsHigh = FrameCells(frame.Height(), offsetY).size();
		for (size_t y = 0; y < cellsHigh; y++) {
			for (size_t x = 0; x < cellsWide; x++) {
				const size_t cell = (size_t)(offsetX / 4) + x +
					((size_t)(offsetY / 4) + y) * columns.size();
				if (cell >= bufferCells)
					return false;

				unsigned int mask = 0x0F;
				if (lastEntry[cell] >= 0) {
					if (hasEqualCells && equalCells.Read(1))
						continue;
					mask = pixelMasks.Read(4);
				}

				uint8_t read[4] = { 0, 0, 0, 0 };
				uint8_t last = 0;
				const unsigned int wanted = BitCount[mask];
				const bool raw = wanted > 0 && hasRawPixels && encodings.Read(1);
				int decoded = 0;
				for (unsigned int i = 0; i < wanted; i++) {
					if (raw) {
						read[i] = (uint8_t)rawPixels.Read(8);
					} else {
						read[i] = last;
						uint32_t step;
						do {
							step = codes.Read(4);
							read[i] = (uint8_t)(read[i] + step);
						} while (step == 15 && !codes.Overrun());
					}
					if (read[i] == last) {
						read[i] = 0;
						break;
					}
					last = read[i];
					decoded++;
				}

				PixelEntry entry;
				int next = decoded - 1;
				for (unsigned int i = 0; i < 4; i++) {
					if (mask & (1u << i))
						entry.value[i] = next >= 0 ? read[next--] : 0;
					else
						entry.value[i] = entries[(size_t)lastEntry[cell]].value[i];
				}
				entry.frame = f;
				entry.frameCell = (unsigned int)(x + y * cellsWide);
				lastEntry[cell] = (int)entries.size();
				entries.push_back(entry);
			}
		}
	}
	if (equalCells.Overrun() || pixelMasks.Overrun() || encodings.Overrun() ||
			rawPixels.Overrun() || codes.Overrun())
		return false;
	for (PixelEntry& entry : entries) {
		for (uint8_t& value : entry.value)
			value = palette[value];
	}

	// Then the frames, each painted over the one before it: a cell with no
	// colours of its own in a frame keeps what the last frame painted there.
	const int width = box.Width(), height = box.Height();
	std::vector<uint8_t> canvas((size_t)width * height, 0);
	std::vector<CellPlace> painted(bufferCells);
	size_t nextEntry = 0;
	out.frames.resize(frameCount);
	for (unsigned int f = 0; f < frameCount; f++) {
		const Box& frame = headers[f].box;
		const int offsetX = frame.left - box.left, offsetY = frame.top - box.top;
		const std::vector<int> cellWidths = FrameCells(frame.Width(), offsetX);
		const std::vector<int> cellHeights = FrameCells(frame.Height(), offsetY);

		unsigned int frameCell = 0;
		int cellY = offsetY;
		for (size_t y = 0; y < cellHeights.size(); cellY += cellHeights[y], y++) {
			int cellX = offsetX;
			for (size_t x = 0; x < cellWidths.size(); cellX += cellWidths[x], x++, frameCell++) {
				const int cellWidth = cellWidths[x], cellHeight = cellHeights[y];
				CellPlace& place = painted[(size_t)(cellX / 4) + (size_t)(cellY / 4) * columns.size()];
				const bool own = nextEntry < entries.size() && entries[nextEntry].frame == f &&
					entries[nextEntry].frameCell == frameCell;
				if (own) {
					const PixelEntry& entry = entries[nextEntry++];
					unsigned int codeBits = 0;
					if (entry.value[0] != entry.value[1])
						codeBits = (entry.value[1] == entry.value[2]) ? 1 : 2;
					for (int py = 0; py < cellHeight; py++) {
						uint8_t* line = &canvas[(size_t)(cellY + py) * width + cellX];
						for (int px = 0; px < cellWidth; px++)
							line[px] = entry.value[codeBits ? codes.Read(codeBits) : 0];
					}
				} else if (place.width != cellWidth || place.height != cellHeight) {
					for (int py = 0; py < cellHeight; py++)
						memset(&canvas[(size_t)(cellY + py) * width + cellX], 0, (size_t)cellWidth);
				} else if (place.x != cellX || place.y != cellY) {
					// Lifted off whole first: where it was and where it goes overlap.
					std::vector<uint8_t> held((size_t)cellWidth * cellHeight);
					for (int py = 0; py < cellHeight; py++)
						memcpy(&held[(size_t)py * cellWidth],
							&canvas[(size_t)(place.y + py) * width + place.x], (size_t)cellWidth);
					for (int py = 0; py < cellHeight; py++)
						memcpy(&canvas[(size_t)(cellY + py) * width + cellX],
							&held[(size_t)py * cellWidth], (size_t)cellWidth);
				}
				place.x = cellX;
				place.y = cellY;
				place.width = cellWidth;
				place.height = cellHeight;
			}
		}

		std::vector<uint8_t>& pixels = out.frames[f];
		pixels.assign((size_t)width * height, 0);
		for (int py = 0; py < frame.Height(); py++)
			memcpy(&pixels[(size_t)(offsetY + py) * width + offsetX],
				&canvas[(size_t)(offsetY + py) * width + offsetX], (size_t)frame.Width());
	}
	if (codes.Overrun()) {
		out = Facing();
		return false;
	}
	out.box = box;
	return true;
}

}
}
