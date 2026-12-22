#include "doctest.h"
#include <vector>
#include "Drawing/ListDrag.h"
#include "ItemForge.h"
#include "ItemForgeLocks.h"

/*
 * What stays still in the Forge's item filter while something in it is locked:
 * where a new rule goes, and where a rule or a group can be moved to.
 */

using namespace ItemForge;

namespace {

// Groups of so many rules each, none of them locked.
Filter Of(const std::vector<unsigned int>& sizes) {
	Filter filter;
	for (unsigned int size : sizes) {
		Group group;
		group.rules.resize(size);
		filter.groups.push_back(group);
	}
	return filter;
}

RulePlace At(unsigned int group, unsigned int index) {
	return { group, index };
}

}

TEST_CASE("A rule is locked by itself or with its group") {
	Filter filter = Of({ 2, 1 });
	filter.groups[0].rules[1].locked = true;
	filter.groups[1].locked = true;

	CHECK_FALSE(IsLocked(filter, At(0, 0)));
	CHECK(IsLocked(filter, At(0, 1)));
	CHECK(IsLocked(filter, At(1, 0)));
	CHECK(HoldsLocked(filter.groups[0]));
	CHECK(HoldsLocked(filter.groups[1]));
	CHECK_FALSE(HoldsLocked(Of({ 2 }).groups[0]));

	// Unlocking the group leaves a rule as it was locked itself.
	filter.groups[0].locked = true;
	CHECK(IsLocked(filter, At(0, 0)));
	filter.groups[0].locked = false;
	CHECK_FALSE(IsLocked(filter, At(0, 0)));
	CHECK(IsLocked(filter, At(0, 1)));
}

TEST_CASE("With nothing locked a new rule goes where it was meant to") {
	const Filter filter = Of({ 2, 0, 3 });
	CHECK(PlaceForRule(filter, 0, true) == At(0, 0));
	CHECK(PlaceForRule(filter, 0, false) == At(0, 2));
	CHECK(PlaceForRule(filter, 1, false) == At(1, 0));
	CHECK(PlaceForRule(filter, 2, false) == At(2, 3));
	CHECK(PlaceForRule(Of({}), 0, false) == At(0, 0));
}

TEST_CASE("A new rule goes under what is locked") {
	Filter filter = Of({ 2, 3, 1 });
	filter.groups[1].rules[1].locked = true;

	CHECK(PlaceForRule(filter, 1, true) == At(1, 2));
	CHECK(PlaceForRule(filter, 1, false) == At(1, 3));
	CHECK(PlaceForRule(filter, 2, true) == At(2, 0));
	// Meant for a group above the locked rule.
	CHECK(PlaceForRule(filter, 0, true) == At(1, 2));
	CHECK(PlaceForRule(filter, 0, false) == At(1, 3));

	CHECK_FALSE(CanPutRule(filter, At(0, 2)));
	CHECK_FALSE(CanPutRule(filter, At(1, 1)));
	CHECK(CanPutRule(filter, At(1, 2)));
	CHECK(CanPutRule(filter, At(2, 0)));
}

TEST_CASE("A new rule goes in the group after a locked one, or in one yet to be made") {
	Filter filter = Of({ 2, 0, 1 });
	filter.groups[1].locked = true;
	CHECK(PlaceForRule(filter, 1, false) == At(2, 1));
	CHECK(PlaceForRule(filter, 0, true) == At(2, 0));
	CHECK_FALSE(CanPutRule(filter, At(1, 0)));

	filter.groups[2].locked = true;
	CHECK(PlaceForRule(filter, 0, false) == At(3, 0));
	CHECK(PlaceForRule(filter, 2, true) == At(3, 0));
	CHECK_FALSE(CanPutRule(filter, At(3, 0)));
}

TEST_CASE("A rule can be taken down past a locked one, and not up past it") {
	Filter filter = Of({ 3, 2 });
	filter.groups[0].rules[1].locked = true;

	CHECK(CanMoveRule(filter, At(0, 0), At(0, 2)));
	CHECK(CanMoveRule(filter, At(0, 0), At(1, 1)));
	CHECK(CanMoveRule(filter, At(1, 1), At(1, 0)));
	CHECK(CanMoveRule(filter, At(1, 1), At(0, 2)));
	CHECK_FALSE(CanMoveRule(filter, At(1, 1), At(0, 1)));
	CHECK_FALSE(CanMoveRule(filter, At(0, 2), At(0, 0)));
	CHECK_FALSE(CanMoveRule(filter, At(0, 1), At(0, 2)));
}

TEST_CASE("The rules above a locked one can be put in another order up there") {
	Filter filter = Of({ 2, 2, 1 });
	filter.groups[2].locked = true;
	CHECK(CanMoveRule(filter, At(1, 1), At(0, 0)));
	CHECK(CanMoveRule(filter, At(0, 1), At(0, 0)));
	CHECK(CanMoveGroup(filter, 1, 0));
}

TEST_CASE("A group with a locked rule in it stays, and nothing under it goes above it") {
	Filter filter = Of({ 1, 2, 1, 0 });
	filter.groups[1].rules[0].locked = true;
	CHECK_FALSE(CanMoveGroup(filter, 1, 2));
	CHECK_FALSE(CanMoveGroup(filter, 2, 1));
	CHECK_FALSE(CanMoveGroup(filter, 3, 0));
	CHECK(CanMoveGroup(filter, 3, 2));
	CHECK(CanMoveGroup(filter, 0, 1));
	CHECK(CanMoveGroup(filter, 0, 3));
}

namespace {

// Every place the list the rules are shown in would let a row of it be put, as a
// group and a place in it, or as a group alone.
std::vector<RulePlace> ListOffers(const Filter& filter, unsigned int group, int rule) {
	std::vector<Drawing::ListTree::Node> nodes;
	std::vector<bool> locked;
	std::vector<unsigned int> groupOf;
	unsigned int row = 0;
	for (unsigned int g = 0; g < filter.groups.size(); g++) {
		if (g == group)
			row = (unsigned int)nodes.size() + (unsigned int)(rule + 1);
		nodes.push_back(Drawing::ListTree::Node(0, true));
		locked.push_back(filter.groups[g].locked);
		groupOf.push_back(g);
		for (unsigned int r = 0; r < filter.groups[g].rules.size(); r++) {
			nodes.push_back(Drawing::ListTree::Node(1));
			locked.push_back(IsLocked(filter, At(g, r)));
			groupOf.push_back(g);
		}
	}
	std::vector<RulePlace> offers;
	for (const Drawing::ListDrag::Landing& each :
			Drawing::ListDrag::Landings(nodes, std::vector<bool>(nodes.size(), true), row, locked)) {
		const RulePlace place = each.parent < 0 ? At(each.at, 0) : At(groupOf[each.parent], each.at);
		if (offers.empty() || !(offers.back() == place))
			offers.push_back(place);
	}
	return offers;
}

}

TEST_CASE("The list offers a row the places the filter lets it have") {
	unsigned int disagreed = 0;
	for (const std::vector<unsigned int>& sizes : std::vector<std::vector<unsigned int>>{
			{ 2, 0, 2 }, { 1, 2, 1 }, { 0, 3, 1 }, { 3 } }) {
		Filter filter = Of(sizes);
		std::vector<bool*> locks;
		for (Group& group : filter.groups) {
			locks.push_back(&group.locked);
			for (ItemForge::Rule& rule : group.rules)
				locks.push_back(&rule.locked);
		}
		for (unsigned int set = 0; set < (1u << locks.size()); set++) {
			for (size_t i = 0; i < locks.size(); i++)
				*locks[i] = (set >> i & 1) != 0;
			for (unsigned int g = 0; g < sizes.size(); g++) {
				std::vector<RulePlace> places;
				for (unsigned int to = 0; to < sizes.size(); to++)
					if (CanMoveGroup(filter, g, to))
						places.push_back(At(to, 0));
				disagreed += places != ListOffers(filter, g, -1);

				for (unsigned int r = 0; r < sizes[g]; r++) {
					places.clear();
					for (unsigned int to = 0; to < sizes.size(); to++)
						for (unsigned int at = 0; at + (to == g ? 1 : 0) <= sizes[to]; at++)
							if (CanMoveRule(filter, At(g, r), At(to, at)))
								places.push_back(At(to, at));
					disagreed += places != ListOffers(filter, g, (int)r);
				}
			}
		}
	}
	CHECK(disagreed == 0);
}
