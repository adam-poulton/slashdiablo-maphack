#pragma once
#include <string>
#include <vector>
#include "ItemForge.h"

/*
 * The items the Forge tries a filter on before a player has added any.
 *
 * They are what the filter BH ships with ranks highest of what can be told as
 * an item lies on the ground: the runes of its first four tiers, the uniques and
 * the set items of its first three, and whatever else is in its first. None has
 * been identified, so none is ranked by how it rolled.
 *
 * Pure. An item is said in a condition's grammar, and ItemSample makes it up.
 */
namespace TestItems {
	struct Group {
		std::string name;
		// The highest tier first, but for the runes, which are from Zod down.
		std::vector<ItemForge::TestItem> items;
	};

	const std::vector<Group>& Presets();
}
