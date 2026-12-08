#pragma once

#include <cstdint>
#include <vector>

namespace Drawing {
namespace Sprite {
	// A rectangle of pixels about a unit's feet, y running down the screen. Every
	// side is a pixel inside it.
	struct Box {
		int left, top, right, bottom;

		Box() : left(0), top(0), right(-1), bottom(-1) {};
		Box(int left, int top, int right, int bottom) :
			left(left), top(top), right(right), bottom(bottom) {};

		int Width() const { return right - left + 1; };
		int Height() const { return bottom - top + 1; };
		bool Empty() const { return right < left || bottom < top; };

		// Grows to hold another as well.
		void Include(const Box& other) {
			if (other.Empty())
				return;
			if (Empty()) {
				*this = other;
				return;
			}
			if (other.left < left) left = other.left;
			if (other.top < top) top = other.top;
			if (other.right > right) right = other.right;
			if (other.bottom > bottom) bottom = other.bottom;
		};
	};

	// One part of a unit seen from one side: every frame of it as indices into
	// the game's palette, 0 for a pixel that is clear. Each frame's pixels cover
	// the whole of the box, a row after a row from its top left.
	struct Facing {
		Box box;
		std::vector<std::vector<uint8_t>> frames;
	};

	// A box wider or taller than this is a file gone wrong, not a unit: the
	// game's largest is under 600.
	const int MostSide = 2048;
	const unsigned int MostFrames = 256;
}
}
