#pragma once

#include <string>
#include "Facing.h"

namespace Drawing {
	class MadeCells;

	// An item as it lies on the ground, out of the game's own archives: what it
	// comes to rest as once it has dropped.
	class GroundSprite {
		private:
			std::string name;
			MadeCells* cells;
			Sprite::Box box;		// about the point it lies at

			GroundSprite() : cells(NULL) {};
			static const GroundSprite* Load(const std::string& name);

		public:
			// The sprite by the file an item's row names, "flphax", or NULL where
			// there is none. It is read the first time it is asked for and kept for
			// good: one is a few kilobytes. Call it from the draw thread in a game.
			static const GroundSprite* Find(const std::string& name);

			const Sprite::Box& GetBox() const { return box; };

			// Draws it lying at x and y, and nothing of it outside the box given.
			void Draw(int x, int y, const Sprite::Box& within) const;
	};
};
