#include "RuleIndex.h"

void FiledRules::File(Rule* rule, const RulePlacement& placement) {
	if (placement.name)
		name.push_back(rule);
	if (placement.description)
		description.push_back(rule);
	if (placement.map)
		map.push_back(rule);
	if (placement.doNotBlock)
		doNotBlock.push_back(rule);
	if (placement.ignore)
		ignore.push_back(rule);
}

RuleLists FiledRules::Deciding() const {
	RuleLists lists = { &map, &doNotBlock, &ignore };
	return lists;
}

void RuleIndex::File(Rule* rule) {
	const RulePlacement placement = PlaceRule(*rule);
	every.File(rule, placement);
	if (!bases)
		return;
	entries.push_back({ rule, placement, rule->CouldMatch(*bases) });
	// What was gathered before this rule is without it.
	byBase.clear();
}

const FiledRules& RuleIndex::For(const ItemFacts& facts) {
	const unsigned int base = bases ? bases->Of(facts) : ItemBases::None;
	if (base == ItemBases::None)
		return every;

	std::unordered_map<unsigned int, FiledRules>::iterator found = byBase.find(base);
	if (found != byBase.end())
		return found->second;

	FiledRules& gathered = byBase[base];
	for (const Entry& entry : entries)
		if (entry.bases[base])
			gathered.File(entry.rule, entry.placement);
	return gathered;
}
