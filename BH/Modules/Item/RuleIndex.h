#pragma once
#include <memory>
#include <unordered_map>
#include <vector>
#include "ItemBases.h"
#include "ItemFilter.h"

// Rules filed by what their actions do, each list in the order they were
// written. A rule is in every list it has a say in.
struct FiledRules {
	std::vector<Rule*> name;
	std::vector<Rule*> description;
	std::vector<Rule*> map;
	std::vector<Rule*> doNotBlock;
	std::vector<Rule*> ignore;

	void File(Rule* rule, const RulePlacement& placement);

	// The lists that decide whether an item is hidden and what is on the map.
	RuleLists Deciding() const;
};

/*
 * The rules of a filter, by the base of the item they are to be put to.
 *
 * A filter runs to thousands of rules and most of them name the items they are
 * for, so an item is put only to those that could match one of its base: a few
 * dozen. What is left out could not have matched, and what is left is in the
 * order it was written, so walking the lists given here decides exactly what
 * walking every rule would. ADR 0022 has why it is the base that is gone by.
 *
 * Holds the rules and does not own them. For the one thread that judges items,
 * since a base's lists are gathered as the first item of it turns up.
 */
class RuleIndex {
	public:
		RuleIndex() {}
		explicit RuleIndex(std::shared_ptr<const ItemBases> known) : bases(known) {}

		// Files a rule after every one filed before it.
		void File(Rule* rule);

		// The rules an item has to be put to, which is all of them for an item of
		// a base the tables do not have.
		const FiledRules& For(const ItemFacts& facts);

		// Every rule filed, whatever it is for.
		const FiledRules& Every() const { return every; }

	private:
		struct Entry {
			Rule* rule;
			RulePlacement placement;
			ItemBases::Set bases;		// those an item it matches could be of
		};

		std::shared_ptr<const ItemBases> bases;
		std::vector<Entry> entries;
		FiledRules every;
		std::unordered_map<unsigned int, FiledRules> byBase;	// gathered so far
};
