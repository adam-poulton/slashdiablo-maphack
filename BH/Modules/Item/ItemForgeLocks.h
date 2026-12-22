#pragma once
#include "ItemForge.h"

/*
 * What a lock on a rule or a group of the Forge's item filter keeps still.
 *
 * A locked rule stays as it is and where it is, and so does every rule of a locked
 * group and the group itself. The first rule an item matches decides about it, so a
 * rule put above a locked one could take its items away without a word of the locked
 * one being changed. So nothing new goes above what is locked, and nothing under it is
 * moved up past it. What is above it already can be put in another order up there, or
 * be taken down past it.
 *
 * A group that is not locked stays where it is, and on or off as it is, while a rule
 * in it is locked, since the rule would go with it. It can still be renamed and added
 * to.
 *
 * A lock decides nothing about an item. Whoever edits a filter asks here first: the
 * filter does not hold itself to any of this.
 *
 * Pure, so it can be tested without the game.
 */
namespace ItemForge {
	// Where a rule is or would be: ahead of the one with that index in its group, or
	// after the last. The start of a group one past the last is the end of the filter.
	struct RulePlace {
		unsigned int group, index;

		bool operator==(const RulePlace& other) const {
			return group == other.group && index == other.index;
		}
		bool operator<(const RulePlace& other) const {
			return group < other.group || (group == other.group && index < other.index);
		}
	};

	// Whether a rule is locked, by itself or with its group.
	bool IsLocked(const Filter& filter, const RulePlace& rule);

	// Whether anything in the group is locked, the group among it.
	bool HoldsLocked(const Group& group);

	// Whether a new rule can be put in a place.
	bool CanPutRule(const Filter& filter, const RulePlace& at);

	// Where a new rule meant for the start or the end of a group goes: there, or as near
	// under that as nothing locked is in the way of. That is the end of the filter, for
	// a group yet to be made, where the last group is locked.
	RulePlace PlaceForRule(const Filter& filter, unsigned int group, bool first);

	// Whether a rule or a group can be moved, to a place counted as it will be once the
	// one moved is there.
	bool CanMoveRule(const Filter& filter, const RulePlace& from, const RulePlace& to);
	bool CanMoveGroup(const Filter& filter, unsigned int from, unsigned int to);
}
