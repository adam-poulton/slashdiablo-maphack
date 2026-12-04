#include "doctest.h"
#include "Drawing/MapIcon/MapIcon.h"
#include <climits>
#include <cmath>
#include <cstdlib>
#include <set>
#include <utility>

/*
 * The shapes a map marker is drawn as.
 *
 * What matters is that a shape is where the marker is: centred on it, growing
 * outwards from it with the size, its border as wide as asked and its fill the
 * rest, and drawn as the markers already on the map have always been drawn at the
 * sizes that stand in for them.
 */

using namespace MapIcon;

namespace {
	typedef std::set<std::pair<int, int>> Pixels;

	struct Bounds {
		int left, top, right, bottom;	// inclusive
	};

	// Every pixel the rects cover, failing if any is covered twice.
	void Add(Pixels& pixels, const std::vector<Rect>& rects) {
		for (const Rect& rect : rects)
			for (int y = rect.y; y < rect.y + rect.height; y++)
				for (int x = rect.x; x < rect.x + rect.width; x++)
					CHECK(pixels.insert(std::make_pair(x, y)).second);
	}

	Pixels Covered(const Raster& raster) {
		Pixels pixels;
		Add(pixels, raster.fill);
		Add(pixels, raster.border);
		return pixels;
	}

	Pixels Covered(const std::vector<Rect>& rects) {
		Pixels pixels;
		Add(pixels, rects);
		return pixels;
	}

	Bounds Measure(const Pixels& pixels) {
		Bounds b = { INT_MAX, INT_MAX, INT_MIN, INT_MIN };
		for (const std::pair<int, int>& pixel : pixels) {
			if (pixel.first < b.left) b.left = pixel.first;
			if (pixel.first > b.right) b.right = pixel.first;
			if (pixel.second < b.top) b.top = pixel.second;
			if (pixel.second > b.bottom) b.bottom = pixel.second;
		}
		return b;
	}

	// From one pixel centre to another, both ends included.
	struct Segment {
		int x1, y1, x2, y2;
	};

	// The pixels a line between pixel centres runs nearest, worked out apart from
	// the code under test.
	void LinePixels(Pixels& pixels, const Segment& line) {
		int dx = line.x2 - line.x1, dy = line.y2 - line.y1;
		int steps = std::abs(dx) > std::abs(dy) ? std::abs(dx) : std::abs(dy);
		// Divided last, so a pixel's worth and a half is exactly that, and rounds
		// away from the middle as the shapes do.
		for (int i = 0; i <= steps; i++) {
			double x = steps == 0 ? line.x1 : line.x1 + (double)(i * dx) / steps;
			double y = steps == 0 ? line.y1 : line.y1 + (double)(i * dy) / steps;
			pixels.insert(std::make_pair((int)std::lround(x), (int)std::lround(y)));
		}
	}

	const Icon Shapes[] = { Square, Circle, Diamond, Triangle, Star, Cross, ThinCross, Plus };
}

TEST_CASE("the thin X at size 1 is two isometric strokes through the centre") {
	const Pixels expected = {
		{ -2, -1 }, { -1, -1 }, { 1, -1 }, { 2, -1 },
		{ 0, 0 },
		{ -2, 1 }, { -1, 1 }, { 1, 1 }, { 2, 1 },
	};
	CHECK(Covered(Rasterize(ThinCross, 1, 0)) == expected);
}

TEST_CASE("the thin X is a pixel thick, so all of it is border") {
	for (unsigned int size = MinSize; size <= MaxSize; size++) {
		INFO("size " << size);
		Raster raster = Rasterize(ThinCross, size, 1);
		CHECK(raster.fill.empty());
		Bounds b = Measure(Covered(raster.border));
		CHECK(b.right - b.left == 4 * (int)size);
		CHECK(b.bottom - b.top == 2 * (int)size);
		// One pixel per column, but the centre's, which both strokes share.
		CHECK(Covered(raster.border).size() == 2 * (4 * size + 1) - 1);
	}
}

TEST_CASE("the X at size 4 is the monster X, its outline a pixel wide") {
	const Segment sides[] = {
		{ 0, -2, 4, -4 }, { 4, -4, 8, -2 }, { 8, -2, 4, 0 }, { 4, 0, 8, 2 },
		{ 8, 2, 4, 4 }, { 4, 4, 0, 2 }, { 0, 2, -4, 4 }, { -4, 4, -8, 2 },
		{ -8, 2, -4, 0 }, { -4, 0, -8, -2 }, { -8, -2, -4, -4 }, { -4, -4, 0, -2 },
	};
	Pixels outline;
	for (const Segment& side : sides)
		LinePixels(outline, side);

	CHECK(Covered(Rasterize(Cross, 4, MinBorder).border) == outline);
}

TEST_CASE("the sides of the X at size 4 are the lines the game draws its own from") {
	// D2Client 0xD2DE8, which the game doubles: each corner is joined to the next.
	const int corners[][2] = {
		{ 0, -1 }, { 2, -2 }, { 4, -1 }, { 2, 0 }, { 4, 1 }, { 2, 2 }, { 0, 1 },
		{ -2, 2 }, { -4, 1 }, { -2, 0 }, { -4, -1 }, { -2, -2 }, { 0, -1 },
	};
	std::vector<Line> game;
	for (int i = 0; i < 12; i++)
		game.push_back(Line{ corners[i][0] * 2, corners[i][1] * 2,
			corners[i + 1][0] * 2, corners[i + 1][1] * 2 });
	CHECK(CrossSides(4) == game);
}

TEST_CASE("a square at size 1 is the 2x2 box chests have always been") {
	Raster raster = Rasterize(Square, 1, 0);

	REQUIRE(raster.fill.size() == 1);
	CHECK(raster.border.empty());
	CHECK(raster.fill[0] == Rect{ -1, -1, 2, 2 });
}

TEST_CASE("a bordered square is a ring around its fill") {
	Raster raster = Rasterize(Square, 4, 1);

	CHECK(Covered(raster) == Covered(Rasterize(Square, 4, 0)));
	Bounds fill = Measure(Covered(raster.fill));
	CHECK(fill.left == -3);
	CHECK(fill.top == -3);
	CHECK(fill.right == 2);
	CHECK(fill.bottom == 2);
	CHECK(Covered(raster.border).size() == 8 * 8 - 6 * 6);
}

TEST_CASE("a border takes the shape's own footprint, whatever its width") {
	for (Icon icon : Shapes) {
		for (unsigned int size = MinSize; size <= MaxSize; size++) {
			Pixels whole = Covered(Rasterize(icon, size, 0));
			for (unsigned int width = MinBorder; width <= MaxBorder; width++) {
				INFO("icon " << std::string(Name(icon)) << " size " << size << " width " << width);
				CHECK(Covered(Rasterize(icon, size, width)) == whole);
			}
		}
	}
}

TEST_CASE("a wider border reaches further in, until it is the whole shape") {
	for (Icon icon : Shapes) {
		size_t whole = Covered(Rasterize(icon, MaxSize, 0)).size();
		Pixels previous = Covered(Rasterize(icon, MaxSize, MinBorder).border);
		for (unsigned int width = MinBorder + 1; width <= MaxBorder; width++) {
			INFO("icon " << std::string(Name(icon)) << " width " << width);
			Pixels border = Covered(Rasterize(icon, MaxSize, width).border);
			CHECK((border.size() > previous.size() || previous.size() == whole));
			for (const std::pair<int, int>& pixel : previous)
				CHECK(border.count(pixel) == 1);
			previous = border;
		}
	}
}

TEST_CASE("every shape is centred on the marker") {
	for (Icon icon : Shapes) {
		for (unsigned int size = MinSize; size <= MaxSize; size++) {
			Bounds b = Measure(Covered(Rasterize(icon, size, 0)));
			INFO("icon " << std::string(Name(icon)) << " size " << size);
			// Even extents cannot be centred on a pixel: they lean one pixel to
			// the top left, as the 2x2 chest box always has.
			CHECK(b.left + b.right >= -1);
			CHECK(b.left + b.right <= 0);
			CHECK(b.top + b.bottom >= -1);
			CHECK(b.top + b.bottom <= 0);
		}
	}
}

TEST_CASE("every shape but the square is its own mirror image") {
	for (Icon icon : Shapes) {
		if (icon == Square)
			continue;
		for (unsigned int size = MinSize; size <= MaxSize; size++) {
			INFO("icon " << std::string(Name(icon)) << " size " << size);
			Pixels pixels = Covered(Rasterize(icon, size, 1));
			for (const std::pair<int, int>& pixel : pixels)
				CHECK(pixels.count(std::make_pair(-pixel.first, pixel.second)) == 1);
		}
	}
}

TEST_CASE("every shape grows with its size") {
	for (Icon icon : Shapes) {
		Bounds previous = Measure(Covered(Rasterize(icon, MinSize, 0)));
		for (unsigned int size = MinSize + 1; size <= MaxSize; size++) {
			Bounds b = Measure(Covered(Rasterize(icon, size, 0)));
			INFO("icon " << std::string(Name(icon)) << " size " << size);
			CHECK(b.right - b.left > previous.right - previous.left);
			previous = b;
		}
	}
}

TEST_CASE("a size or width outside the range is the nearest end of it") {
	CHECK(Covered(Rasterize(Circle, 0, 0)) == Covered(Rasterize(Circle, MinSize, 0)));
	CHECK(Covered(Rasterize(Circle, 100, 0)) == Covered(Rasterize(Circle, MaxSize, 0)));
	CHECK(Covered(Rasterize(Circle, MaxSize, 100).border) ==
		Covered(Rasterize(Circle, MaxSize, MaxBorder).border));
}

TEST_CASE("nothing is drawn for no icon or for the game's sprite") {
	for (Icon icon : { None, Chest }) {
		Raster raster = Rasterize(icon, 4, 1);
		CHECK(raster.fill.empty());
		CHECK(raster.border.empty());
		CHECK_FALSE(IsShape(icon));
	}
	for (Icon icon : Shapes)
		CHECK(IsShape(icon));
}

TEST_CASE("no colour at all draws nothing") {
	CHECK_FALSE(Look(NoColor, NoColor, 1).Draws());
	CHECK(Look(0xFF, NoColor, 1).Draws());
	CHECK(Look(NoColor, 0xFF, 1).Draws());
	// Black is a colour like any other.
	CHECK(Look(0x00, NoColor, 1).Draws());
}

TEST_CASE("the extent of a raster is the box around everything it covers") {
	for (int i = 0; i < IconCount; i++) {
		for (unsigned int size = MinSize; size <= MaxSize; size++) {
			Raster raster = Rasterize((Icon)i, size, 1);
			Pixels pixels = Covered(raster);
			Rect bounds = Extent(raster);
			if (pixels.empty()) {
				CHECK(bounds == Rect{ 0, 0, 0, 0 });
				continue;
			}
			int left = INT_MAX, top = INT_MAX, right = INT_MIN, bottom = INT_MIN;
			for (const std::pair<int, int>& pixel : pixels) {
				left = (std::min)(left, pixel.first);
				right = (std::max)(right, pixel.first);
				top = (std::min)(top, pixel.second);
				bottom = (std::max)(bottom, pixel.second);
			}
			CHECK(bounds == Rect{ left, top, right - left + 1, bottom - top + 1 });
		}
	}
}

TEST_CASE("a shape is magnified as far as the room around its centre allows") {
	// Four pixels either side of the centre, in a box with twenty either side.
	CHECK(FitScale(Rect{ -4, -4, 8, 8 }, 40, 40, 8) == 5);
	// The tighter way decides.
	CHECK(FitScale(Rect{ -4, -4, 8, 8 }, 40, 16, 8) == 2);
	// Off centre, the longer reach is the one that has to fit.
	CHECK(FitScale(Rect{ -2, -1, 8, 2 }, 40, 40, 8) == 3);
}

TEST_CASE("magnifying stops at the most asked for and never goes below once") {
	CHECK(FitScale(Rect{ -1, -1, 2, 2 }, 200, 200, 6) == 6);
	CHECK(FitScale(Rect{ -30, -30, 60, 60 }, 40, 40, 6) == 1);
	CHECK(FitScale(Rect{ 0, 0, 0, 0 }, 40, 40, 6) == 6);
	CHECK(FitScale(Rect{ -1, -1, 2, 2 }, 200, 200, 0) == 1);
}

TEST_CASE("every icon's name reads back as that icon") {
	for (int i = 0; i < IconCount; i++) {
		Icon parsed = None;
		REQUIRE(Parse(Name((Icon)i), &parsed));
		CHECK(parsed == (Icon)i);
	}
}

TEST_CASE("names are read whatever their case") {
	Icon parsed = None;
	REQUIRE(Parse("Diamond", &parsed));
	CHECK(parsed == Diamond);
}

TEST_CASE("an unknown name leaves the icon alone") {
	Icon parsed = Plus;
	CHECK_FALSE(Parse("hexagon", &parsed));
	CHECK(parsed == Plus);
}
