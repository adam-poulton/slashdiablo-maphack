#pragma once

#include <map>
#include <utility>
#include <vector>
#include "MapTiles.h"

namespace Drawing {
	class MadeCells;

	// A place in the game's world to draw things on, out of the game's own archives:
	// the middle of the star in the Chaos Sanctuary. It is drawn life size, in the
	// colours of the act the player is in, since those are all the game has to draw
	// with.
	//
	// It is put together as it is first drawn, a square at a time for those in view,
	// which takes a few milliseconds each. Drawn on the draw thread in a game.
	class MapScene {
		private:
			MapTiles::Scene scene;
			bool laid;
			std::vector<uint8_t> palette;			// of the act it is in
			int act;								// whose colours the squares are in, or -1
			std::vector<uint8_t> nearest;
			std::map<std::pair<int, int>, MadeCells*> squares;	// NULL for one with nothing in it

			MapScene();
			void Follow(int nowIn);
			const MadeCells* Square(int column, int row);

		public:
			static MapScene& Star();

			// Draws what is around a point of it, so many pixels right and down of
			// its middle, with that point at x and y and nothing outside the box,
			// whose sides are pixels inside it. What there is no ground for is left
			// as it was.
			void Draw(int x, int y, int fromMiddleX, int fromMiddleY, const Sprite::Box& within);
	};
};
