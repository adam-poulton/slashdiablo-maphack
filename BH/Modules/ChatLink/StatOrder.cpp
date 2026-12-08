#include "StatOrder.h"
#include <utility>

namespace StatOrder {

namespace {

// D2Common 0x713B0: lower priority first, signed 16 bit.
int Compare(const Row& a, const Row& b) {
	if (a.priority < b.priority)
		return -1;
	return a.priority != b.priority ? 1 : 0;
}

// Ranges of eight or fewer are selection sorted from the top down, the
// greatest of what is left going to its end (D2Common 0x1B40).
const size_t Cutoff = 8;

void ShortSort(std::vector<Row>& rows, size_t lo, size_t hi) {
	while (hi > lo) {
		size_t max = lo;
		for (size_t p = lo + 1; p <= hi; p++) {
			if (Compare(rows[p], rows[max]) > 0)
				max = p;
		}
		std::swap(rows[max], rows[hi]);
		hi--;
	}
}

}	// namespace

/*
 * Indexes stand in for the CRT's pointers. Its pointers can step one element
 * below lo, which an unsigned index cannot, so loguy and higuy are signed.
 */
void Qsort(std::vector<Row>& rows) {
	if (rows.size() < 2)
		return;

	std::vector<std::pair<size_t, size_t> > stack;
	size_t lo = 0;
	size_t hi = rows.size() - 1;

	for (;;) {
		size_t size = hi - lo + 1;
		if (size <= Cutoff) {
			ShortSort(rows, lo, hi);
		} else {
			size_t mid = lo + size / 2;
			if (Compare(rows[lo], rows[mid]) > 0)
				std::swap(rows[lo], rows[mid]);
			if (Compare(rows[lo], rows[hi]) > 0)
				std::swap(rows[lo], rows[hi]);
			if (Compare(rows[mid], rows[hi]) > 0)
				std::swap(rows[mid], rows[hi]);

			long long loguy = (long long)lo;
			long long higuy = (long long)hi;
			long long m = (long long)mid;
			for (;;) {
				if (m > loguy) {
					do {
						loguy++;
					} while (loguy < m && Compare(rows[(size_t)loguy], rows[(size_t)m]) <= 0);
				}
				if (m <= loguy) {
					do {
						loguy++;
					} while (loguy <= (long long)hi &&
						Compare(rows[(size_t)loguy], rows[(size_t)m]) <= 0);
				}
				do {
					higuy--;
				} while (higuy > m && Compare(rows[(size_t)higuy], rows[(size_t)m]) > 0);
				if (higuy < loguy)
					break;
				std::swap(rows[(size_t)loguy], rows[(size_t)higuy]);
				if (m == higuy)
					m = loguy;
			}

			higuy++;
			if (m < higuy) {
				do {
					higuy--;
				} while (higuy > m && Compare(rows[(size_t)higuy], rows[(size_t)m]) == 0);
			}
			if (m >= higuy) {
				do {
					higuy--;
				} while (higuy > (long long)lo &&
					Compare(rows[(size_t)higuy], rows[(size_t)m]) == 0);
			}

			if (higuy - (long long)lo >= (long long)hi - loguy) {
				if ((long long)lo < higuy)
					stack.push_back(std::make_pair(lo, (size_t)higuy));
				if (loguy < (long long)hi) {
					lo = (size_t)loguy;
					continue;
				}
			} else {
				if (loguy < (long long)hi)
					stack.push_back(std::make_pair((size_t)loguy, hi));
				if ((long long)lo < higuy) {
					hi = (size_t)higuy;
					continue;
				}
			}
		}
		if (stack.empty())
			return;
		lo = stack.back().first;
		hi = stack.back().second;
		stack.pop_back();
	}
}

std::vector<unsigned int> Walk(const std::vector<Row>& rows) {
	std::vector<Row> sorted(rows);
	Qsort(sorted);
	std::vector<unsigned int> stats;
	for (size_t i = 0; i < sorted.size(); i++)
		stats.push_back(sorted[i].stat);
	return stats;
}

}
