#include "doctest.h"
#include "../BH/Drawing/Layout/WholeRows.h"

/*
 * Which rows of a part that is folding are shown: those that are whole.
 */

using Drawing::WholeRows;

TEST_CASE("A row is shown once the whole of it has room") {
	CHECK(WholeRows({ 22, 29, 22 }, 0) == 0);
	CHECK(WholeRows({ 22, 29, 22 }, 21) == 0);
	CHECK(WholeRows({ 22, 29, 22 }, 22) == 1);
	CHECK(WholeRows({ 22, 29, 22 }, 50) == 1);
	CHECK(WholeRows({ 22, 29, 22 }, 51) == 2);
	CHECK(WholeRows({ 22, 29, 22 }, 73) == 3);
	CHECK(WholeRows({ 22, 29, 22 }, 500) == 3);
}

TEST_CASE("A shorter row after one without the room is not shown ahead of it") {
	CHECK(WholeRows({ 40, 10 }, 20) == 0);
}

TEST_CASE("A part above the room it has shows nothing") {
	CHECK(WholeRows({ 22 }, -30) == 0);
	CHECK(WholeRows({}, 100) == 0);
}