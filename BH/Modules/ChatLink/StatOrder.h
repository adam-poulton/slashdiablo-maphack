#pragma once
#include <vector>

/*
 * The order the game describes an item's stats in.
 *
 * D2Common, loading ItemStatCost.txt (0x73F48 to 0x73FEA), takes each row
 * with a descfunc, in row order, as a pair of its stat id and descpriority,
 * and sorts the pairs with its C runtime's qsort (0x1BB0, the Visual C++ 2005
 * one) on descpriority alone, lowest first (comparator 0x713B0). qsort is not
 * stable, so stats of equal priority come out in an order only that qsort
 * decides. D2Client's item description (0x55B20) walks that order, and each
 * stat's sub indexes lowest first, adding a line for each; the tooltip shows
 * the last line added at the top.
 *
 * Pure, so the tests reach it with no game.
 */
namespace StatOrder {

	struct Row {
		unsigned int stat;
		short priority;
	};

	// The stat ids of the rows in the order the game walks them.
	std::vector<unsigned int> Walk(const std::vector<Row>& rows);

	// Visual C++ 2005's qsort, step for step, on rows compared by priority.
	void Qsort(std::vector<Row>& rows);
}
