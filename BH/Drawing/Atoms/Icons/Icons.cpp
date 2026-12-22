#include "Icons.h"
#include <algorithm>
#include "../Boxhook/Boxhook.h"
#ifdef BH_AGENT
#include "../../../Modules/AgentDriver/DrawLog.h"
#endif

using namespace Drawing;

// Every mark is built from boxes, a diagonal included. The game's renderer and
// D2GL each rasterise a line differently, neither to the pixels it was asked
// for, but draw a box to the same ones.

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

// A run of length pixels at 45 degrees from x and y, stepping across by
// stepX and down by stepY, each -1 or 1. Each pixel is a box of the size given:
// 1 by 2 for a stroke two pixels deep, 2 by 1 for one two pixels across, since
// a single pixel of diagonal is lost against a busy background at the game's
// size.
void Diagonal(unsigned int x, unsigned int y, int stepX, int stepY, unsigned int length,
		unsigned int width, unsigned int height, int color) {
	for (unsigned int i = 0; i < length; i++)
		Bar(x + stepX * (int)i, y + stepY * (int)i, width, height, color);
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
	// Each arm runs from its end to the point, the second stopping short of the
	// point the first has drawn.
	if (kind == Icons::ChevronRight) {
		const unsigned int left = x + deep, top = y + along;
		Diagonal(left, top, 1, 1, half + 1, 2, 1, color);
		Diagonal(left, top + width - 1, 1, -1, half, 2, 1, color);
		return;
	}
	const unsigned int left = x + along, top = y + deep;
	const unsigned int ends = kind == Icons::ChevronDown ? top : top + half;
	const int toPoint = kind == Icons::ChevronDown ? 1 : -1;
	Diagonal(left, ends, 1, toPoint, half + 1, 1, 2, color);
	Diagonal(left + width - 1, ends, -1, toPoint, half, 1, 2, color);
}

#ifdef BH_AGENT
// What a scenario calls each mark when it looks for one in the draw log.
const char* NameOf(Icons::Kind kind) {
	switch (kind) {
		case Icons::Close: return "close";
		case Icons::Filter: return "filter";
		case Icons::ChevronDown: return "chevron-down";
		case Icons::ChevronUp: return "chevron-up";
		case Icons::ChevronRight: return "chevron-right";
		case Icons::Plus: return "plus";
		case Icons::Minus: return "minus";
		case Icons::Check: return "check";
		case Icons::Search: return "search";
		case Icons::Grip: return "grip";
		case Icons::Handle: return "handle";
		case Icons::Warning: return "warning";
		case Icons::Lock: return "lock";
	}
	return "unknown";
}
#endif

}	// namespace

void Icons::Draw(Kind kind, unsigned int x, unsigned int y, unsigned int side, int color) {
	if (side == 0)
		return;
#ifdef BH_AGENT
	Agent::DrawLog::Icon(NameOf(kind), (int)x, (int)y, (int)side, (unsigned int)color);
#endif
	const unsigned int band = (side >= 12) ? 2 : 1;
	const unsigned int width = Odd(side);
	const unsigned int inset = (side - width) / 2;

	switch (kind) {
		case Close:
			// Corner to corner of the square: an odd side meets in a pixel, an
			// even one in four.
			Diagonal(x, y, 1, 1, side, 1, 1, color);
			Diagonal(x + side - 1, y, -1, 1, side, 1, 1, color);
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
			// Down a third of the way along, and up from there to the far side,
			// at 45 degrees and two pixels deep, with the two columns where the
			// arms meet level.
			const unsigned int drop = side / 3;
			const unsigned int lowest = (side - 1 + drop) / 2;
			const unsigned int height = lowest + 2;
			const unsigned int top = y + (side > height ? (side - height) / 2 : 0);
			for (unsigned int col = 0; col < side; col++) {
				const unsigned int rise = side - 1 - col;
				Bar(x + col, top + (col + drop < rise ? col + drop : rise), 1, 2, color);
			}
			break;
		}
		case Search: {
			// A ring two thirds of the square, and a handle from its bottom right
			// to the corner of the square.
			const unsigned int ring = Odd(side * 2 / 3);
			Bar(x + 1, y, ring - 2, 1, color);
			Bar(x + 1, y + ring - 1, ring - 2, 1, color);
			Bar(x, y + 1, 1, ring - 2, color);
			Bar(x + ring - 1, y + 1, 1, ring - 2, color);
			Diagonal(x + ring - 1, y + ring - 2, 1, 1, side - ring + 1, 1, 2, color);
			break;
		}
		case Grip:
			for (unsigned int row = 0; row < 3; row++)
				for (unsigned int col = 0; col + row < 3; col++)
					if (side >= 4 + col * 3 && side >= 4 + row * 3)
						Bar(x + side - 4 - (col * 3), y + side - 4 - (row * 3), 2, 2, color);
			break;
		case Handle: {
			// Dots two pixels square, the columns two apart and the rows one, in
			// the middle of the square.
			const unsigned int left = side > 6 ? (side - 6) / 2 : 0;
			const unsigned int top = side > 8 ? (side - 8) / 2 : 0;
			for (unsigned int row = 0; row < 3; row++)
				for (unsigned int col = 0; col < 2; col++)
					Bar(x + left + col * 4, y + top + row * 3, 2, 2, color);
			break;
		}
		case Warning: {
			// A pixel wider each side every second row, down to the whole width.
			const unsigned int half = width / 2;
			const unsigned int height = half * 2;
			const unsigned int middle = x + inset + half;
			const unsigned int top = y + (side - height) / 2;
			for (unsigned int row = 0; row < height; row++) {
				const unsigned int reach = (row + 1) / 2;
				const bool cut = (row >= height * 3 / 10 && row + 3 < height) || row + 2 == height;
				if (cut && reach > 0) {
					Bar(middle - reach, top + row, reach, 1, color);
					Bar(middle + 1, top + row, reach, 1, color);
				} else {
					Bar(middle - reach, top + row, 2 * reach + 1, 1, color);
				}
			}
			break;
		}
		case Lock: {
			// The shackle stands in from the body by a pixel at a row's size.
			const unsigned int body = side * 5 / 8;
			const unsigned int top = y + side - body;
			const unsigned int shackle = Odd(width * 3 / 4);
			const unsigned int left = x + inset + (width - shackle) / 2;
			Bar(left + 1, y, shackle - 2, 1, color);
			Bar(left, y + 1, 1, side - body - 1, color);
			Bar(left + shackle - 1, y + 1, 1, side - body - 1, color);

			const unsigned int hole = Odd(width / 5), over = body * 2 / 5;
			const unsigned int deep = (std::max)(1u, body / 4), beside = (width - hole) / 2;
			Bar(x + inset, top, width, over, color);
			Bar(x + inset, top + over, beside, deep, color);
			Bar(x + inset + beside + hole, top + over, beside, deep, color);
			Bar(x + inset, top + over + deep, width, body - over - deep, color);
			break;
		}
	}
}
