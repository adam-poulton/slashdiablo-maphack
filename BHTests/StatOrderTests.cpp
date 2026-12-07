#include "doctest.h"
#include <algorithm>
#include <cstdlib>
#include <vector>
#include "Modules/ChatLink/StatOrder.h"

/*
 * The order the game describes stats in: its qsort on descpriority, unstable
 * as that qsort is.
 */

using StatOrder::Row;

namespace {

Row R(unsigned int stat, short priority) {
	Row row;
	row.stat = stat;
	row.priority = priority;
	return row;
}

}	// namespace

TEST_CASE("stats are walked lowest priority first") {
	std::vector<Row> rows;
	rows.push_back(R(1, 50));
	rows.push_back(R(2, -3));
	rows.push_back(R(3, 200));
	std::vector<unsigned int> walk = StatOrder::Walk(rows);
	REQUIRE(walk.size() == 3);
	CHECK(walk[0] == 2);
	CHECK(walk[1] == 1);
	CHECK(walk[2] == 3);
}

TEST_CASE("a short run of equal priorities comes out as the selection sort leaves it") {
	// Three rows take the selection sort, which moves the first of the greatest
	// to the end each pass: A and C swap, so C comes before A.
	std::vector<Row> rows;
	rows.push_back(R(10, 1));	// A
	rows.push_back(R(11, 0));	// B
	rows.push_back(R(12, 1));	// C
	std::vector<unsigned int> walk = StatOrder::Walk(rows);
	REQUIRE(walk.size() == 3);
	CHECK(walk[0] == 11);
	CHECK(walk[1] == 12);
	CHECK(walk[2] == 10);
}

TEST_CASE("a long run of one priority is left as it is") {
	std::vector<Row> rows;
	for (unsigned int i = 0; i < 40; i++)
		rows.push_back(R(i, 7));
	std::vector<unsigned int> walk = StatOrder::Walk(rows);
	for (unsigned int i = 0; i < 40; i++)
		CHECK(walk[i] == i);
}

TEST_CASE("any rows come out sorted, each row once") {
	srand(12345);
	for (int round = 0; round < 200; round++) {
		std::vector<Row> rows;
		size_t count = (size_t)(rand() % 400);
		for (size_t i = 0; i < count; i++)
			rows.push_back(R((unsigned int)i, (short)(rand() % 12 - 3)));
		std::vector<Row> sorted(rows);
		StatOrder::Qsort(sorted);
		REQUIRE(sorted.size() == rows.size());
		std::vector<unsigned int> seen;
		for (size_t i = 0; i < sorted.size(); i++) {
			if (i > 0)
				CHECK(sorted[i - 1].priority <= sorted[i].priority);
			seen.push_back(sorted[i].stat);
		}
		std::sort(seen.begin(), seen.end());
		for (size_t i = 0; i < seen.size(); i++)
			CHECK(seen[i] == i);
	}
}
