#include "Icons.h"
#include "../Boxhook/Boxhook.h"
#include "../Linehook/Linehook.h"

using namespace Drawing;

namespace {

// The nearest odd number at or below, and never nothing. A mark drawn out of
// odd widths has a middle pixel to be centred on.
unsigned int Odd(unsigned int size) {
	if (size < 1)
		return 1;
	return ((size % 2) == 0) ? (size - 1) : size;
}

void Bar(unsigned int x, unsigned int y, unsigned int width, unsigned int height, int color) {
	Boxhook::Draw(x, y, width, height, color, BTNormal);
}

// A stroke two pixels deep: the line, and the same line a pixel lower. One
// pixel of diagonal is lost against a busy background at the game's size.
void Stroke(unsigned int x, unsigned int y, unsigned int x2, unsigned int y2, int color) {
	Linehook::Draw(x, y, x2, y2, color);
	Linehook::Draw(x, y + 1, x2, y2 + 1, color);
}

// Three bars, each narrower than the one above and centred on it: the funnel a
// filter is drawn as everywhere, and the shape that survives being drawn at a
// dozen pixels, which a funnel with an outline does not.
void DrawFilter(unsigned int x, unsigned int y, unsigned int side, int color) {
	const unsigned int band = (side >= 12) ? 2 : 1;
	const unsigned int width = Odd(side);
	const unsigned int bars[] = { width, Odd(width * 3 / 5), Odd(width / 3) };
	const unsigned int middle = x + ((side - width) / 2) + (width / 2);
	for (unsigned int bar = 0; bar < 3; bar++)
		Bar(middle - (bars[bar] / 2), y + ((bar * (side - band)) / 2), bars[bar], band, color);
}

// An arrowhead as wide as the square and half as deep, in the middle of it.
// Down and up are the same head turned over; right is it turned on its side.
void DrawChevron(Icons::Kind kind, unsigned int x, unsigned int y, unsigned int side, int color) {
	const unsigned int width = Odd(side);
	const unsigned int half = width / 2;
	const unsigned int depth = half + 2;	// the head, and the second pixel of its stroke
	const unsigned int along = (side - width) / 2;
	const unsigned int deep = side > depth ? (side - depth) / 2 : 0;
	if (kind == Icons::ChevronRight) {
		const unsigned int left = x + deep, top = y + along;
		Linehook::Draw(left, top, left + half, top + half, color);
		Linehook::Draw(left + 1, top, left + half + 1, top + half, color);
		Linehook::Draw(left, top + width - 1, left + half, top + half, color);
		Linehook::Draw(left + 1, top + width - 1, left + half + 1, top + half, color);
		return;
	}
	const unsigned int left = x + along, top = y + deep;
	const unsigned int point = kind == Icons::ChevronDown ? top + half : top;
	const unsigned int ends = kind == Icons::ChevronDown ? top : top + half;
	Stroke(left, ends, left + half, point, color);
	Stroke(left + width - 1, ends, left + half, point, color);
}

}	// namespace

void Icons::Draw(Kind kind, unsigned int x, unsigned int y, unsigned int side, int color) {
	if (side == 0)
		return;
	const unsigned int band = (side >= 12) ? 2 : 1;
	const unsigned int width = Odd(side);
	const unsigned int inset = (side - width) / 2;

	switch (kind) {
		case Close:
			Linehook::Draw(x, y, x + side, y + side, color);
			Linehook::Draw(x + side, y, x, y + side, color);
			break;
		case Filter:
			DrawFilter(x, y, side, color);
			break;
		case ChevronDown:
		case ChevronUp:
		case ChevronRight:
			DrawChevron(kind, x, y, side, color);
			break;
		case Plus:
			Bar(x + (side - band) / 2, y + inset, band, width, color);
			// And the bar across, which a minus is all of.
		case Minus:
			Bar(x + inset, y + (side - band) / 2, width, band, color);
			break;
		case Check: {
			// Down to an elbow a third of the way along, and up from it to the
			// far side: both at the slope a pixel grid draws cleanly. That makes
			// the mark wider than it is tall, so it spans the square across and
			// sits in the middle of it down.
			const unsigned int shortArm = side / 3;
			const unsigned int longArm = side - 1 - shortArm;
			const unsigned int height = longArm + 2;	// the rise, and the stroke's second pixel
			const unsigned int top = y + (side > height ? (side - height) / 2 : 0);
			const unsigned int elbowX = x + shortArm;
			const unsigned int elbowY = top + longArm;
			Stroke(x, elbowY - shortArm, elbowX, elbowY, color);
			Stroke(elbowX, elbowY, x + side - 1, top, color);
			break;
		}
		case Search: {
			// A ring two thirds of the square, and a handle from it to the corner.
			const unsigned int ring = Odd(side * 2 / 3);
			Bar(x + 1, y, ring - 2, 1, color);
			Bar(x + 1, y + ring - 1, ring - 2, 1, color);
			Bar(x, y + 1, 1, ring - 2, color);
			Bar(x + ring - 1, y + 1, 1, ring - 2, color);
			Stroke(x + ring - 1, y + ring - 1, x + side - 1, y + side - 2, color);
			break;
		}
		case Grip:
			for (unsigned int row = 0; row < 3; row++)
				for (unsigned int col = 0; col + row < 3; col++)
					if (side >= 4 + col * 3 && side >= 4 + row * 3)
						Bar(x + side - 4 - (col * 3), y + side - 4 - (row * 3), 2, 2, color);
			break;
	}
}
