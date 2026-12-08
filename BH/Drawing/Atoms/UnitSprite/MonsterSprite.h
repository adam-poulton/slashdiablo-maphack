#pragma once

#include <string>
#include "SpriteSheet.h"

struct CellFile;

namespace Drawing {
	// A monster as the game draws it in the world, standing and turning over the
	// frames of that as it does there, out of the game's own archives.
	class MonsterSprite {
		private:
			std::string name;
			Sprite::Sheet sheet;
			CellFile* cells;
			unsigned long long usedAt;		// by the count of sprites asked for

			MonsterSprite() : cells(NULL), usedAt(0) {};
			~MonsterSprite();

			static MonsterSprite* Load(const Sprite::Look& look, const std::string& name);

			void ForgetTextures() const;

		public:
			// The sprite a look is drawn as, or NULL where its files cannot be
			// read. It is put together the first time it is asked for, which takes
			// a few milliseconds, and the last few asked for are kept: one asked
			// for long ago is put together again. So a caller asks each frame it
			// draws and keeps no pointer between frames. Call it from the draw
			// thread in a game, which is when the game has its palette.
			static const MonsterSprite* Find(const Sprite::Look& look);

			// Has the next draw of every sprite hand it to the renderer again.
			// Call it from the game's thread in the menus, as for the item
			// pictures: the renderer drops its textures between games.
			static void ForgetAllTextures();

			// What every frame fits in, about the point the monster stands on.
			const Sprite::Box& GetBox() const { return sheet.box; };
			unsigned int GetXSize() const { return (unsigned int)sheet.box.Width(); };
			unsigned int GetYSize() const { return (unsigned int)sheet.box.Height(); };

			// Draws the frame the clock has reached with the top left corner of
			// the box at x and y, or only so many of the box's lines from the one
			// given, and nothing left of the first column or right of the last.
			void Draw(int x, int y) const { Draw(x, y, 0, GetYSize(), x, x + (int)GetXSize() - 1); };
			void Draw(int x, int y, unsigned int firstLine, unsigned int lines, int firstColumn,
				int lastColumn) const;
	};
};
