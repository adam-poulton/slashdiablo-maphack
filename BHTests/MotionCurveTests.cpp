#include "doctest.h"
#include "../BH/Drawing/Motion/MotionCurve.h"

/*
 * Where something sliding into place is, so long after it set off.
 */

using namespace Drawing::Motion;

TEST_CASE("Something sliding starts where it was and ends where it is wanted") {
	CHECK(Eased(10, 110, 0, 120) == 10);
	CHECK(Eased(10, 110, 120, 120) == 110);
	// Asked after the time is up, it is still where it was wanted.
	CHECK(Eased(10, 110, 500, 120) == 110);
	// A clock that has gone backwards leaves it where it started.
	CHECK(Eased(10, 110, -5, 120) == 10);
}

TEST_CASE("It covers most of the way in the first half of the time") {
	// Half the time is three quarters of the way.
	CHECK(Eased(0, 100, 60, 120) == 75);
	CHECK(Eased(0, 100, 30, 120) > 40);
	CHECK(Eased(0, 100, 90, 120) < 100);
}

TEST_CASE("It never goes back on itself, nor past the end") {
	int last = 0;
	for (int elapsed = 0; elapsed <= 130; elapsed++) {
		const int now = Eased(0, 26, elapsed, 120);
		CHECK(now >= last);
		CHECK(now <= 26);
		last = now;
	}
}

TEST_CASE("It slides the other way as it slides forwards") {
	CHECK(Eased(100, 0, 0, 120) == 100);
	CHECK(Eased(100, 0, 60, 120) == 25);
	CHECK(Eased(100, 0, 120, 120) == 0);
}

TEST_CASE("With no time to take, it is there at once") {
	CHECK(Eased(0, 100, 0, 0) == 100);
	CHECK(Eased(5, 5, 60, 120) == 5);
}
