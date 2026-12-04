#include "ItemForgeSeed.h"
#include <algorithm>
#include "ConditionRows.h"

namespace ItemForge {
	Rule SeedRule(const Catalogue::Source& source,
			const std::vector<Catalogue::Source>& catalogue) {
		ConditionRows::Rows rows;
		rows.items = source.baseCode;
		if (source.rarity == RarityUnique)
			rows.quality = ConditionRows::Unique;
		else if (source.rarity == RaritySet)
			rows.quality = ConditionRows::Set;

		Rule rule;
		rule.enabled = false;
		rule.condition = ConditionRows::Write(rows);
		if (rows.quality != ConditionRows::AnyQuality) {
			const auto sameBase = [&source](const Catalogue::Source& other) {
				return other.baseCode == source.baseCode;
			};
			if (std::count_if(catalogue.begin(), catalogue.end(), sameBase) <= 1)
				rule.name = source.name;
		}
		return rule;
	}
}
