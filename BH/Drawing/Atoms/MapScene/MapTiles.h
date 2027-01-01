#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>
#include "../UnitSprite/Facing.h"

/*
 * A piece of one of the game's maps put together as the game draws it: the ground,
 * and what stands on it, out of the .ds1 that says which tile goes where and the
 * .dt1 files the tiles are in.
 *
 * Pure. The files are handed in, and what comes out is pixels as indices into the
 * palette of the act the tiles are of, 0 where there is nothing.
 */
namespace Drawing {
namespace MapTiles {
	// Between one tile and the next along a side of the map, on the screen.
	const int StepX = 80, StepY = 40;

	// One of the tiles the map has a place for.
	struct Tile {
		Sprite::Box box;				// about the corner its place is counted from
		std::vector<uint8_t> pixels;	// a row after a row of the box
	};

	// The tiles of some .dt1 files. Each is put together as it is first asked for,
	// since a map has a use for few of them.
	class TileSet {
		private:
			// Which way a tile faces, and its two numbers, as a .ds1 names it.
			typedef std::tuple<int, int, int> Name;
			struct Place {
				size_t file, header;
			};
			std::vector<std::vector<uint8_t>> files;
			std::map<Name, Place> places;
			std::map<Name, Tile> made;

		public:
			// False for a file that is not a .dt1 or is cut short.
			bool Add(const std::vector<uint8_t>& file);

			// The first tile by that name, or NULL where there is none. It is the
			// set's own.
			const Tile* Find(int orientation, int main, int sub);
	};

	class Scene {
		private:
			struct Stamp {
				const Tile* tile;
				int x, y;
			};
			TileSet tiles;
			std::vector<Stamp> stamps;		// back to front

			Scene(const Scene&);
			Scene& operator=(const Scene&);

		public:
			Scene() {};

			// Lays the tiles out. False where the map cannot be read, or none of its
			// tiles are in the files.
			bool Lay(const std::vector<uint8_t>& map, const std::vector<std::vector<uint8_t>>& files);

			// The middle of the ground of a tile, by its place in the map.
			static int MiddleX(int column, int row) { return (column - row) * StepX + StepX; };
			static int MiddleY(int column, int row) { return (column + row) * StepY + StepY; };

			// What is in a rectangle of it, a row after a row.
			std::vector<uint8_t> Paint(int left, int top, int width, int height) const;
	};

	// For each colour of one palette, the nearest of another: of 256 colours of
	// three bytes each. The first of a palette is for clear, and stays so.
	std::vector<uint8_t> MatchPalette(const std::vector<uint8_t>& from, const std::vector<uint8_t>& to);
}
}
