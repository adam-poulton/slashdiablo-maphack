#pragma once
#include <map>
#include <string>
#include "../BH/ItemTables.h"

/*
 * What the game's tables say of the bases items are made on, for a test that
 * makes items up.
 *
 * Most are the rows a session recorded. A base it has no record of is given the
 * row of one that is of the same kind and grade, with its own name and level.
 */
namespace BaseFixture {
	std::map<std::string, ItemAttributes>& Bases();

	// The row of an item code, or NULL where there is none.
	ItemAttributes* LookUp(const std::string& code);
}
