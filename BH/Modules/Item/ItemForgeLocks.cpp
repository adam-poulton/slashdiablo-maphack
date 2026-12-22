#include "ItemForgeLocks.h"
#include <algorithm>

namespace ItemForge {
	namespace {
		RulePlace EndOf(const Filter& filter) {
			return { (unsigned int)filter.groups.size(), 0 };
		}

		// The first place with nothing locked between it and one further down: straight
		// after the last locked thing ahead of that one, or the start of the filter.
		RulePlace FirstClear(const Filter& filter, const RulePlace& before) {
			const unsigned int groups = (unsigned int)filter.groups.size();
			for (unsigned int g = (std::min)(before.group + 1, groups); g-- > 0; ) {
				const Group& group = filter.groups[g];
				if (group.locked)
					return { g + 1, 0 };
				const unsigned int held = (unsigned int)group.rules.size();
				for (unsigned int r = g == before.group ? (std::min)(before.index, held) : held; r-- > 0; )
					if (group.rules[r].locked)
						return { g, r + 1 };
			}
			return { 0, 0 };
		}

		// Whether a rule from further down, or from nowhere, can go in a place.
		bool Takes(const Filter& filter, const RulePlace& from, const RulePlace& to) {
			return to.group < filter.groups.size() && !filter.groups[to.group].locked &&
				!(to < FirstClear(filter, from));
		}
	}

	bool IsLocked(const Filter& filter, const RulePlace& rule) {
		const Group& group = filter.groups[rule.group];
		return group.locked || group.rules[rule.index].locked;
	}

	bool HoldsLocked(const Group& group) {
		return group.locked || std::any_of(group.rules.begin(), group.rules.end(),
			[](const Rule& rule) { return rule.locked; });
	}

	bool CanPutRule(const Filter& filter, const RulePlace& at) {
		return Takes(filter, EndOf(filter), at);
	}

	RulePlace PlaceForRule(const Filter& filter, unsigned int group, bool first) {
		// Nothing after this place is locked, so whichever group it is in takes a rule.
		const RulePlace clear = FirstClear(filter, EndOf(filter));
		const unsigned int into = (std::max)(group, clear.group);
		if (into >= filter.groups.size())
			return EndOf(filter);
		if (!first)
			return { into, (unsigned int)filter.groups[into].rules.size() };
		return { into, into == clear.group ? clear.index : 0 };
	}

	bool CanMoveRule(const Filter& filter, const RulePlace& from, const RulePlace& to) {
		return !IsLocked(filter, from) && Takes(filter, from, to);
	}

	bool CanMoveGroup(const Filter& filter, unsigned int from, unsigned int to) {
		if (HoldsLocked(filter.groups[from]))
			return false;
		for (unsigned int passed = to; passed < from; passed++)
			if (HoldsLocked(filter.groups[passed]))
				return false;
		return true;
	}
}
