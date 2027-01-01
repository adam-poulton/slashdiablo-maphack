#include "doctest.h"
#include <vector>
#include "Modules/Forge/GroundSpots.h"

/*
 * Where items are put down for their labels to be looked at on the ground.
 */

using namespace GroundSpots;

TEST_CASE("One item lies in the middle, under the room its label needs") {
	const Ground ground = Lay({ { 30, 30, 20, 10 } }, 200, 8, 6);
	REQUIRE(ground.spots.size() == 1);
	CHECK(ground.spots[0].x == 0);
	CHECK(ground.spots[0].y == 20);
	CHECK(ground.height == 30);
}

TEST_CASE("Items fill a row before the next is started, and each row is round the middle") {
	const std::vector<Room> items(5, { 20, 20, 10, 10 });
	const Ground ground = Lay(items, 100, 10, 4);
	REQUIRE(ground.spots.size() == 5);
	CHECK(ground.spots[0].x == -25);
	CHECK(ground.spots[1].x == 25);
	CHECK(ground.spots[2].x == -25);
	CHECK(ground.spots[4].x == 0);
	CHECK(ground.spots[2].y == 34);
	CHECK(ground.height == 3 * 20 + 2 * 4);
	CHECK(ground.rows == std::vector<int>({ 0, 24, 48 }));
}

TEST_CASE("No two rooms are over each other, whatever their sizes") {
	std::vector<Room> items;
	for (int i = 0; i < 40; i++)
		items.push_back({ 10 + i * 7 % 45, 12 + i * 11 % 50, 8 + i * 5 % 30, 4 + i % 9 });
	const int width = 300, clear = 5;
	const Ground ground = Lay(items, width, clear, clear);
	REQUIRE(ground.spots.size() == items.size());
	for (size_t a = 0; a < items.size(); a++) {
		const Spot& one = ground.spots[a];
		CHECK(one.x - items[a].left >= -width / 2);
		CHECK(one.x + items[a].right <= width / 2);
		CHECK(one.y - items[a].above >= 0);
		CHECK(one.y + items[a].below <= ground.height);
		for (size_t b = a + 1; b < items.size(); b++) {
			const Spot& other = ground.spots[b];
			const bool beside = one.x + items[a].right + clear <= other.x - items[b].left ||
				other.x + items[b].right + clear <= one.x - items[a].left;
			const bool over = one.y + items[a].below + clear <= other.y - items[b].above ||
				other.y + items[b].below + clear <= one.y - items[a].above;
			CHECK((beside || over));
		}
	}
}

TEST_CASE("One wider than the ground has a row to itself") {
	const Ground ground = Lay({ { 10, 10, 5, 5 }, { 90, 90, 5, 5 }, { 10, 10, 5, 5 } }, 100, 4, 4);
	CHECK(ground.spots[0].y < ground.spots[1].y);
	CHECK(ground.spots[1].y < ground.spots[2].y);
}

TEST_CASE("A way no longer than there is ground for is followed as it is, and a longer one in step") {
	CHECK(Within(-150, -150, 120, 200) == -150);
	CHECK(Within(120, -150, 120, 200) == 120);
	CHECK(Within(-800, -800, 780, 200) == -200);
	CHECK(Within(0, -800, 780, 200) == 0);
	CHECK(Within(400, -800, 780, 200) == 100);
	CHECK(Within(780, -800, 780, 200) == 195);
}

TEST_CASE("No items take no ground") {
	CHECK(Lay({}, 100, 4, 4).height == 0);
}
