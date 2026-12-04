#pragma once
#include <vector>
#include "../../Catalogue/Source.h"
#include "ItemForge.h"

/*
 * A rule started from something in the catalogues.
 *
 * It asks for the base the source is made on and, where the source is a unique
 * or a piece of a set, for that quality. Both are known of an item lying
 * unidentified, which nothing the source rolls is, so the rule matches it on
 * the ground. A base asks for no quality: one item is never plain and another
 * never anything else, and which is meant is for the player to add.
 */
namespace ItemForge {
	// catalogue is everything of the source's own kind. The rule takes the
	// source's name only where nothing else of that kind is made on its base.
	// The unique rings all match the one rule, so it goes by what it asks, as
	// "Unique Ring", and so does the rule for a base.
	//
	// Switched off, to be looked over first.
	Rule SeedRule(const Catalogue::Source& source,
		const std::vector<Catalogue::Source>& catalogue);
}
