#include "MapTiles.h"
#include <algorithm>
#include <climits>
#include <cstring>

namespace Drawing {
namespace MapTiles {

namespace {

// A file read a number at a time, which answers 0 past its end and remembers that
// it was asked to go there.
class Reader {
	private:
		const std::vector<uint8_t>& bytes;
		bool whole;

	public:
		explicit Reader(const std::vector<uint8_t>& bytes) : bytes(bytes), whole(true) {};

		bool Has(size_t at, size_t length) const {
			return at <= bytes.size() && bytes.size() - at >= length;
		};
		template <class Number> Number Get(size_t at) {
			Number value = 0;
			if (Has(at, sizeof(value)))
				memcpy(&value, &bytes[at], sizeof(value));
			else
				whole = false;
			return value;
		};
		bool Whole() const { return whole; };
};

// Of a .dt1: its two version numbers, how many tiles it has and where the first
// header is; and what of a header is read.
const int TileVersions[] = { 7, 6 };
const size_t TileCountAt = 268, TileHeadersAt = 272, TileHeaderSize = 96;
const size_t OrientationAt = 20, MainAt = 24, SubAt = 28, BlocksAt = 72, BlockCountAt = 80;
const size_t BlockHeaderSize = 20;
const int MostTiles = 4096, MostBlocks = 1024;

// The block of a floor's tile that is a diamond, its lines one after another with
// nothing between them. Any other is held as runs.
const int DiamondFormat = 1;
const int DiamondLines = 15;
const int DiamondLeft[DiamondLines] = { 14, 12, 10, 8, 6, 4, 2, 0, 2, 4, 6, 8, 10, 12, 14 };
const int DiamondSide = 32;

// What a place in the map can hold, by the way its tile faces: nothing that is
// drawn, for a way in or out and a shadow, and for a corner another tile with it.
const int WayIn = 10, WayOut = 11, Roof = 15;
const int Corner = 3, CornerRest = 4;
const int Floor = 0;

// A wall's tile is counted from the foot of its place and a floor's from the top.
const int WallDrop = 80;

const int MostSize = 128;			// tiles along a side of a map
const int MostLayers = 4;
const size_t CellSize = 4;

struct Dot {
	int x, y;
	uint8_t color;
};

void ReadDiamond(const uint8_t* data, size_t length, int left, int top, std::vector<Dot>& dots) {
	size_t at = 0;
	for (int y = 0; y < DiamondLines; y++)
		for (int x = DiamondLeft[y]; x < DiamondSide - DiamondLeft[y] && at < length; x++, at++)
			if (data[at])
				dots.push_back({ left + x, top + y, data[at] });
}

// Pairs of how many pixels are clear and how many follow with a colour each, and a
// pair of nothing at the end of a line.
void ReadRuns(const uint8_t* data, size_t length, int left, int top, std::vector<Dot>& dots) {
	int x = 0, y = 0;
	for (size_t at = 0; at + 1 < length;) {
		const int clear = data[at], run = data[at + 1];
		at += 2;
		if (clear == 0 && run == 0) {
			x = 0;
			y++;
			continue;
		}
		x += clear;
		for (int i = 0; i < run && at < length; i++, at++, x++)
			if (data[at])
				dots.push_back({ left + x, top + y, data[at] });
	}
}

}	// namespace

bool TileSet::Add(const std::vector<uint8_t>& file) {
	Reader read(file);
	const int count = read.Get<int32_t>(TileCountAt);
	const size_t headers = read.Get<uint32_t>(TileHeadersAt);
	if (read.Get<int32_t>(0) != TileVersions[0] || read.Get<int32_t>(4) != TileVersions[1] ||
			count < 0 || count > MostTiles || !read.Has(headers, count * TileHeaderSize))
		return false;
	for (int i = 0; i < count; i++) {
		const size_t header = headers + i * TileHeaderSize;
		const Name name(read.Get<int32_t>(header + OrientationAt), read.Get<int32_t>(header + MainAt),
			read.Get<int32_t>(header + SubAt));
		places.insert({ name, { files.size(), header } });
	}
	files.push_back(file);
	return true;
}

const Tile* TileSet::Find(int orientation, int main, int sub) {
	const Name name(orientation, main, sub);
	const std::map<Name, Tile>::const_iterator known = made.find(name);
	if (known != made.end())
		return &known->second;
	const std::map<Name, Place>::const_iterator place = places.find(name);
	if (place == places.end())
		return NULL;

	const std::vector<uint8_t>& file = files[place->second.file];
	Reader read(file);
	const size_t blocks = read.Get<uint32_t>(place->second.header + BlocksAt);
	const int count = (std::min)(read.Get<int32_t>(place->second.header + BlockCountAt), MostBlocks);
	std::vector<Dot> dots;
	for (int i = 0; i < count; i++) {
		const size_t header = blocks + i * BlockHeaderSize;
		const int x = read.Get<int16_t>(header), y = read.Get<int16_t>(header + 2);
		const int format = read.Get<int16_t>(header + 8);
		const size_t length = read.Get<uint32_t>(header + 10);
		const size_t data = blocks + read.Get<uint32_t>(header + 16);
		if (!read.Whole() || length == 0 || !read.Has(data, length))
			break;
		if (format == DiamondFormat)
			ReadDiamond(&file[data], length, x, y, dots);
		else
			ReadRuns(&file[data], length, x, y, dots);
	}

	Tile tile;
	for (const Dot& dot : dots)
		tile.box.Include(Sprite::Box(dot.x, dot.y, dot.x, dot.y));
	if (tile.box.Width() > Sprite::MostSide || tile.box.Height() > Sprite::MostSide)
		tile.box = Sprite::Box();
	if (!tile.box.Empty()) {
		tile.pixels.assign((size_t)tile.box.Width() * tile.box.Height(), 0);
		for (const Dot& dot : dots)
			tile.pixels[(size_t)(dot.y - tile.box.top) * tile.box.Width() + (dot.x - tile.box.left)] =
				dot.color;
	}
	return &made.insert({ name, tile }).first->second;
}

bool Scene::Lay(const std::vector<uint8_t>& map, const std::vector<std::vector<uint8_t>>& files) {
	stamps.clear();
	for (const std::vector<uint8_t>& file : files)
		if (!tiles.Add(file))
			return false;

	// What is in a map's head has grown with its version.
	Reader read(map);
	size_t at = 0;
	auto number = [&]() {
		const int value = read.Get<int32_t>(at);
		at += sizeof(int32_t);
		return value;
	};
	const int version = number();
	const int width = number() + 1, height = number() + 1;
	if (version >= 8)
		number();		// the act
	if (version >= 10)
		number();		// how the layer of its special places is held
	if (version >= 3) {
		const int names = number();
		for (int i = 0; i < names && read.Whole(); i++)
			while (read.Get<uint8_t>(at++) != 0) {}
	}
	if (version >= 9 && version <= 13)
		at += 2 * sizeof(int32_t);
	const int walls = version >= 4 ? number() : 1;
	const int floors = version >= 16 ? number() : 1;
	if (!read.Whole() || width < 1 || width > MostSize || height < 1 || height > MostSize ||
			walls < 0 || walls > MostLayers || floors < 0 || floors > MostLayers)
		return false;

	// Each layer of walls is followed by which way each of them faces, and the
	// floors come after them all.
	const size_t layer = (size_t)width * height * CellSize;
	if (!read.Has(at, layer * (2 * walls + floors)))
		return false;
	auto stamp = [&](size_t cell, int orientation, int column, int row, int drop) {
		const uint8_t* of = &map[cell];
		const bool empty = of[0] == 0, hidden = (of[3] & 0x80) != 0;
		if (empty || hidden)
			return;
		const Tile* tile = tiles.Find(orientation, (of[2] >> 4) + ((of[3] & 3) << 4), of[1]);
		if (tile && !tile->box.Empty())
			stamps.push_back({ tile, (column - row) * StepX, (column + row) * StepY + drop });
	};
	const size_t firstFloor = at + layer * 2 * walls;
	for (int f = 0; f < floors; f++)
		for (int row = 0; row < height; row++)
			for (int column = 0; column < width; column++)
				stamp(firstFloor + f * layer + (size_t)(row * width + column) * CellSize, Floor,
					column, row, 0);
	for (int row = 0; row < height; row++)
		for (int column = 0; column < width; column++)
			for (int w = 0; w < walls; w++) {
				const size_t cell = at + 2 * w * layer + (size_t)(row * width + column) * CellSize;
				const int facing = map[cell + layer];
				if (facing == WayIn || facing == WayOut || facing == Roof)
					continue;
				stamp(cell, facing, column, row, WallDrop);
				if (facing == Corner)
					stamp(cell, CornerRest, column, row, WallDrop);
			}
	return !stamps.empty();
}

std::vector<uint8_t> Scene::Paint(int left, int top, int width, int height) const {
	std::vector<uint8_t> pixels((size_t)width * height, 0);
	for (const Stamp& stamp : stamps) {
		const Sprite::Box& box = stamp.tile->box;
		const int x = stamp.x + box.left - left, y = stamp.y + box.top - top;
		const int across = box.Width();
		const int fromX = (std::max)(0, -x), toX = (std::min)(across, width - x);
		const int fromY = (std::max)(0, -y), toY = (std::min)(box.Height(), height - y);
		for (int line = fromY; line < toY; line++) {
			const uint8_t* from = &stamp.tile->pixels[(size_t)line * across];
			uint8_t* to = &pixels[(size_t)(y + line) * width];
			for (int i = fromX; i < toX; i++)
				if (from[i])
					to[x + i] = from[i];
		}
	}
	return pixels;
}

std::vector<uint8_t> MatchPalette(const std::vector<uint8_t>& from, const std::vector<uint8_t>& to) {
	const size_t colors = 256, parts = 3;
	std::vector<uint8_t> nearest(colors, 0);
	if (from.size() < colors * parts || to.size() < colors * parts)
		return nearest;
	for (size_t color = 1; color < colors; color++) {
		int least = INT_MAX;
		for (size_t each = 1; each < colors; each++) {
			int apart = 0;
			for (size_t part = 0; part < parts; part++) {
				const int by = (int)from[color * parts + part] - (int)to[each * parts + part];
				apart += by * by;
			}
			if (apart < least) {
				least = apart;
				nearest[color] = (uint8_t)each;
			}
		}
	}
	return nearest;
}

}
}
