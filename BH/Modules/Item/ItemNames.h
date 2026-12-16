#pragma once
#include <functional>
#include <string>
#include <utility>
#include <vector>
#include "ConditionRows.h"
#include "ConditionStats.h"

/*
 * What the items a condition can name are called.
 *
 * A condition names an item by its three letter code, and a kind of item by one
 * of the filter's own words, neither of which a player knows. These are the
 * names to pick them by and to show them as: the item's name as the game has
 * it, and a few words for each kind.
 *
 * Pure. The items and their names are handed in, since they are the game's.
 */
namespace ItemNames {
	struct Entry {
		std::string word;		// as a condition writes it: a code, or a kind's word
		std::string name;		// as it is shown
		std::string search;		// what typing is matched against, in lower case
		bool kind;				// a kind of item, where false is one item
	};

	// Every kind of item, then every item by name, from the items given as their
	// code and what the game calls them. Two items the game calls alike are told
	// apart by their codes after their names.
	std::vector<Entry> Build(const std::vector<std::pair<std::string, std::string>>& items);

	// What a condition's word is shown as: the name of the item or kind it is,
	// or the word itself where it is neither.
	std::string NameOf(const std::vector<Entry>& entries, const std::string& word);

	// The words of a row of items, which are written with spaces between them,
	// and back.
	std::vector<std::string> Words(const std::string& items);
	std::string Joined(const std::vector<std::string>& words);

	// What a row of items says while it is not being searched: their names, or
	// as many of them as there is room for and a count of the rest, so a long
	// row ends in a number and not part of a name.
	std::string Summary(const std::vector<Entry>& entries, const std::vector<std::string>& words,
		const std::function<bool(const std::string&)>& fits);

	// What a condition asks, in a few words, for something that has no name of
	// its own to go by: "Unique Thresher, Ring, ethereal, 4 sockets". most is
	// the room its items' names are given, and names what the game calls the
	// skills and stats it asks about. Whatever the rows cannot hold is said as it
	// is written, and no condition at all is every item.
	std::string Describe(const std::vector<Entry>& entries, const ConditionRows::Rows& rows,
		size_t most, const ConditionStats::Names& names = ConditionStats::Names());

	// The first range in the rows that runs backwards, by the name of its row
	// in the form, such as "Sockets 4 to 2 runs backwards", or nothing where
	// none does.
	std::string Backwards(const ConditionRows::Rows& rows);
}
