#pragma once

namespace Drawing {
	// Where a menu goes beside what it was opened by.
	namespace MenuPlace {
		struct Point {
			unsigned int x, y;
		};

		struct Rect {
			unsigned int x, y, width, height;

			Rect() : x(0), y(0), width(0), height(0) {};
			Rect(unsigned int x, unsigned int y, unsigned int width, unsigned int height) :
				x(x), y(y), width(width), height(height) {};

			bool Contains(unsigned int atX, unsigned int atY) const {
				return atX >= x && atY >= y && atX < x + width && atY < y + height;
			};
		};

		enum Side { Under, Over };

		// The side of something with more of the screen beyond it.
		inline Side RoomierSide(const Rect& by, unsigned int screenHeight) {
			return by.y + by.height / 2 > screenHeight / 2 ? Over : Under;
		}

		// On the side asked for, a gap clear, with their left edges in line; on the
		// other side where the screen has no room on that one; and beside it where
		// there is room on neither.
		inline Point By(const Rect& by, unsigned int menuHeight, unsigned int gap,
				unsigned int screenHeight, Side side) {
			const unsigned int foot = by.y + by.height + gap;
			const bool fitsUnder = foot + menuHeight <= screenHeight;
			const bool fitsOver = by.y >= menuHeight + gap;
			if (fitsOver && (side == Over || !fitsUnder))
				return { by.x, by.y - gap - menuHeight };
			if (fitsUnder)
				return { by.x, foot };
			return { by.x + by.width + gap, foot };
		}

		// Beside the menu whose row opened it, its top at the height asked for:
		// on the right, lapping over the menu's edge by so many pixels, and on the
		// left where the screen has no room on the right. Moved up as far as it
		// takes to end on the screen.
		inline Point Beside(const Rect& menu, unsigned int top, unsigned int width,
				unsigned int height, unsigned int lap, unsigned int screenWidth,
				unsigned int screenHeight) {
			const unsigned int right = menu.x + menu.width - lap;
			const bool fitsLeft = menu.x + lap >= width;
			const unsigned int x = right + width <= screenWidth || !fitsLeft ? right :
				menu.x + lap - width;
			if (top + height > screenHeight)
				top = screenHeight > height ? screenHeight - height : 0;
			return { x, top };
		}
	}
}
