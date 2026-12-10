#include "doctest.h"
#include "../BH/Drawing/Layout/Columns.h"

/*
 * How a panel's width is cut into columns, at the widths where they come and go.
 */

using namespace Drawing;

TEST_CASE("A list takes its share of the width between its least and its most") {
	CHECK(Columns::Side(600, 28, 220, 320) == 220);
	CHECK(Columns::Side(1000, 28, 220, 320) == 280);
	CHECK(Columns::Side(1340, 28, 220, 320) == 320);
}

TEST_CASE("Paired fields go side by side only where the widest of each fits") {
	Columns::Pair narrow = Columns::Fields(515, 16, 300, 200);
	CHECK(narrow.first == 515);
	CHECK(narrow.second == 0);

	Columns::Pair exact = Columns::Fields(516, 16, 300, 200);
	CHECK(exact.first == 300);
	CHECK(exact.second == 316);
}

TEST_CASE("Paired fields have half each once both fit in a half") {
	Columns::Pair wide = Columns::Fields(816, 16, 300, 200);
	CHECK(wide.first == 400);
	CHECK(wide.second == 416);

	// The second needs more than half, so the first gives way to it.
	Columns::Pair uneven = Columns::Fields(616, 16, 200, 350);
	CHECK(uneven.first == 200);
	CHECK(uneven.second == 216);
}

TEST_CASE("A previewed form goes to two columns where both fit beside the preview") {
	Columns::Previewed one = Columns::WithPreview(581, 16, 200, 150, 260);
	CHECK(one.second == 0);
	CHECK(one.previewAt == one.column + 16);
	CHECK(one.previewAt + one.previewWidth == 581);

	Columns::Previewed two = Columns::WithPreview(582, 16, 200, 150, 260);
	CHECK(two.column == 200);
	CHECK(two.second == 216);
	CHECK(two.previewAt == 432);
	CHECK(two.previewWidth == 150);
}

TEST_CASE("A preview stops at its most and the form takes the rest") {
	Columns::Previewed wide = Columns::WithPreview(1002, 16, 200, 150, 260);
	CHECK(wide.previewWidth == 260);
	CHECK(wide.previewAt + wide.previewWidth == 1002);
	CHECK(wide.column == 355);
	CHECK(wide.second == 371);
}

TEST_CASE("Blocks are broken into two columns where the taller is shortest") {
	CHECK(Columns::Balance({}) == 0);
	CHECK(Columns::Balance({ 40 }) == 1);
	CHECK(Columns::Balance({ 40, 40 }) == 1);
	CHECK(Columns::Balance({ 84, 84, 52, 84, 116, 84, 116, 36 }) == 4);
	CHECK(Columns::Balance({ 20, 20, 200 }) == 2);
	CHECK(Columns::Balance({ 200, 20, 20 }) == 1);
}

TEST_CASE("Of two breaks as good the first column is given more") {
	// 30 beside 50, or 50 beside 30.
	CHECK(Columns::Balance({ 30, 20, 30 }) == 2);
	CHECK(Columns::Balance({ 0, 0 }) == 1);
}
