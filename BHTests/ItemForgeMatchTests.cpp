#include "doctest.h"
#include <functional>
#include <string>
#include <vector>
#include "Drawing/MapIcon/MapIcon.h"
#include "ItemForgeMatch.h"
#include "ItemForgeShared.h"
#include "ItemTables.h"
#include "Modules/Shop/ShopHighlights.h"

/*
 * A verdict of the Forge's handed on as the older filter hands one on, and the
 * filter as it is held between the game, the window and the file.
 */

using namespace ItemForge;

namespace {

struct NoStats : StatSource {
	std::vector<StatEntry> none;
	int Stat(unsigned int stat, unsigned int sub) const override { return 0; }
	const std::vector<StatEntry>& Stats() const override { return none; }
};

Look Marked(unsigned int fill, unsigned int pingLevel) {
	Look look;
	look.marker.icon = MapIcon::Square;
	look.marker.fillColor = fill;
	look.pingLevel = pingLevel;
	return look;
}

Verdict Shown(const Look& look) {
	Verdict verdict;
	verdict.claimed = true;
	verdict.look = look;
	return verdict;
}

}  // namespace

TEST_CASE("A look pings where it has a marker that draws or a colour to be said in") {
	Look look;
	CHECK_FALSE(Pings(look));

	look.notify = NotifyOff;
	CHECK_FALSE(Pings(look));
	look.notify = 8;
	CHECK(Pings(look));

	look = Look();
	look.marker.line = true;
	CHECK(Pings(look));
	CHECK(Pings(Marked(0x60, 0)));
}

TEST_CASE("A rule's action carries its marker and what the older filter's carries") {
	Look look = Marked(0x60, 3);
	look.marker.borderColor = 0x9B;
	look.notify = 8;
	look.noTracking = true;

	Action action = ActionFor(look);
	REQUIRE(action.marker == &look.marker);
	CHECK(action.pingLevel == 3);
	CHECK(action.notifyColor == 8);
	CHECK(action.noTracking);
	CHECK(action.stopProcessing);
	// The shop tints what it highlights with a rule's colour.
	CHECK(ShopHighlights::BackdropColor({ &action }, ShopHighlights::ColorFromRule, 0x20) == 0x9B);

	look.marker.borderColor = MapIcon::NoColor;
	action = ActionFor(look);
	CHECK(ShopHighlights::BackdropColor({ &action }, ShopHighlights::ColorFromRule, 0x20) == 0x60);

	look.notify = NotifyOff;
	CHECK(ActionFor(look).notifyColor == DEAD_COLOR);
	look.notify = NotifyDefault;
	CHECK(ActionFor(look).notifyColor == UNDEFINED_COLOR);
}

TEST_CASE("A hidden item is blocked and nothing more is said of it") {
	Verdict verdict = Shown(Marked(0x60, 0));
	verdict.hide = true;
	Action action = ActionFor(verdict.look);

	RuleMatch match = MatchFor(verdict, &action, 0);
	CHECK(match.blocked);
	CHECK(IsItemBlocked(match.ignoreIndex, match.keepIndex));
	CHECK_FALSE(match.showOnMap);
	CHECK(match.mapActions.empty());
}

TEST_CASE("A shown item is kept, and is on the map where its look pings") {
	Verdict plain = Shown(Look());
	Action none = ActionFor(plain.look);
	RuleMatch match = MatchFor(plain, &none, 0);
	CHECK_FALSE(match.blocked);
	CHECK_FALSE(IsItemBlocked(match.ignoreIndex, match.keepIndex));
	CHECK_FALSE(match.showOnMap);
	CHECK(match.mapActions.empty());

	Verdict marked = Shown(Marked(0x60, 0));
	marked.look.notify = 8;
	marked.look.noTracking = true;
	Action action = ActionFor(marked.look);
	match = MatchFor(marked, &action, 0);
	CHECK(match.showOnMap);
	CHECK(match.color == 8);
	CHECK(match.noTracking);
	CHECK(match.pingLevel == 0);
	REQUIRE(match.mapActions.size() == 1);
	CHECK(match.mapActions[0] == &action);
}

TEST_CASE("A rule above the ping level keeps its item and says nothing about the map") {
	Verdict verdict = Shown(Marked(0x60, 5));
	Action action = ActionFor(verdict.look);

	RuleMatch match = MatchFor(verdict, &action, 3);
	CHECK_FALSE(match.blocked);
	CHECK_FALSE(match.showOnMap);
	// Still handed on, for whoever checks an action's level for itself.
	REQUIRE(match.mapActions.size() == 1);
	CHECK(match.mapActions[0]->pingLevel == 5);

	CHECK(MatchFor(verdict, &action, 5).showOnMap);
}

TEST_CASE("A filter judges an item into a match, or leaves it alone") {
	ItemAttributes attrs = {};
	NoStats stats;
	ItemFacts ring = {};
	ring.attrs = &attrs;
	ring.stats = &stats;
	ring.code[0] = 'r'; ring.code[1] = 'i'; ring.code[2] = 'n';
	ring.quality = ITEM_QUALITY_UNIQUE;

	Filter filter = Defaults();
	Group group;
	group.name = "Rings";
	ItemForge::Rule junk;
	junk.condition = "rin MAG";
	junk.hide = true;
	ItemForge::Rule best;
	best.condition = "rin UNI";
	best.tier = "T1";
	best.sets = 0;
	group.rules.push_back(junk);
	group.rules.push_back(best);
	filter.groups.push_back(group);

	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	Matcher matcher(filter, settings);
	CHECK(matcher.Problems().empty());
	FilterContext context = {};

	RuleMatch match;
	Verdict verdict;
	REQUIRE(matcher.Judge(ring, context, 0, match, verdict));
	CHECK(verdict.rule == 1);
	CHECK(match.showOnMap);
	CHECK(match.color == 8);
	REQUIRE(match.mapActions.size() == 1);
	REQUIRE(match.mapActions[0]->marker != NULL);
	CHECK(match.mapActions[0]->marker->fillColor == 0x60);
	CHECK(match.mapActions[0]->marker->line);

	ring.quality = ITEM_QUALITY_MAGIC;
	REQUIRE(matcher.Judge(ring, context, 0, match, verdict));
	CHECK(match.blocked);

	ring.quality = ITEM_QUALITY_RARE;
	match = RuleMatch();
	match.color = 3;
	CHECK_FALSE(matcher.Judge(ring, context, 0, match, verdict));
	CHECK(match.color == 3);
}

TEST_CASE("What the older filter stacks on the map is one marker") {
	Action action;
	CHECK_FALSE(MarkerFor({ &action }, 0).Draws());

	action.borderColor = action.colorOnMap = 0x60;
	action.pingLevel = 3;
	MapIconStyle marker = MarkerFor({ &action }, 3);
	CHECK(marker.icon == MapIcon::Square);
	CHECK(marker.size == 4);
	CHECK(marker.fillColor == 0x60);
	CHECK(marker.borderColor == MapIcon::NoColor);
	CHECK_FALSE(MarkerFor({ &action }, 2).Draws());

	// A dot covers the middle of the box, and leaves what is round it.
	Action dot;
	dot.dotColor = 0x00;
	dot.lineColor = 0x68;
	marker = MarkerFor({ &action, &dot }, 3);
	CHECK(marker.size == 4);
	CHECK(marker.fillColor == 0x00);
	CHECK(marker.borderColor == 0x60);
	CHECK(marker.borderWidth == 2);
	CHECK(marker.line);
	CHECK(marker.lineColor == 0x68);

	// A larger box drawn after a smaller one covers it.
	marker = MarkerFor({ &dot, &action }, 3);
	CHECK(marker.fillColor == 0x60);
	CHECK(marker.borderColor == MapIcon::NoColor);

	marker = MarkerFor({ &dot }, 3);
	CHECK(marker.size == 2);
	CHECK(marker.fillColor == 0x00);
}

TEST_CASE("A rule's marker is what is drawn for it") {
	Look look = Marked(0x60, 3);
	look.marker.size = 6;
	Action action = ActionFor(look);
	CHECK(MarkerFor({ &action }, 3) == look.marker);
	CHECK_FALSE(MarkerFor({ &action }, 2).Draws());
}

TEST_CASE("The filter starts as a new install has it and moves on when it changes") {
	Shared shared;
	CHECK(shared.Get() == Defaults());
	for (int list = 0; list < Shared::ListCount; list++)
		CHECK(shared.IsDefault((Shared::List)list));

	unsigned int revision = shared.Revision();
	shared.Set(Defaults());
	CHECK(shared.Revision() == revision);

	Filter edited = Defaults();
	edited.tiers[0].look.pingLevel = 2;
	shared.Set(edited);
	CHECK(shared.Revision() != revision);
	CHECK_FALSE(shared.IsDefault(Shared::Tiers));
	CHECK(shared.IsDefault(Shared::NameParts));
	CHECK(shared.IsDefault(Shared::Groups));
	CHECK(shared.Get().tiers[0].look.pingLevel == 2);
}

namespace {

// A filter with something in each of its lists that a new install does not have.
Filter Edited() {
	Filter edited = Defaults();
	Group group;
	group.name = "Runes";
	ItemForge::Rule rule;
	rule.condition = "RUNE>28";
	rule.tier = "T1";
	rule.sets = PingLevel;
	rule.look.pingLevel = 2;
	group.rules.push_back(rule);
	edited.groups.push_back(group);
	edited.tiers[0].look.pingLevel = 3;
	edited.nameParts.erase(edited.nameParts.begin());
	edited.testItems.push_back({ "My rune", "r30" });
	Normalize(edited);
	return edited;
}

}  // namespace

TEST_CASE("Each list is a piece of text that reads back as it was") {
	Shared shared;
	shared.Set(Edited());

	Shared other;
	for (int list = 0; list < Shared::ListCount; list++) {
		std::string text = shared.ListJson((Shared::List)list);
		other.SetListJson((Shared::List)list, &text);
	}
	CHECK(other.Get() == shared.Get());
	for (int list = 0; list < Shared::ListCount; list++)
		CHECK(other.ListJson((Shared::List)list) == shared.ListJson((Shared::List)list));
}

TEST_CASE("An edit is in force once it is kept, and not before") {
	Shared shared;
	const unsigned int inForce = shared.InForceRevision();
	CHECK(shared.InForce() == Defaults());
	CHECK_FALSE(shared.HasChanges());

	shared.Set(Edited());
	CHECK(shared.Get() == Edited());
	CHECK(shared.InForce() == Defaults());
	CHECK(shared.InForceRevision() == inForce);
	for (int list = 0; list < Shared::ListCount; list++)
		CHECK(shared.Changed((Shared::List)list));
	CHECK(shared.HasChanges());
	CHECK(shared.RulesChanged());

	// Kept a list at a time, as a save keeps them.
	shared.Keep(Shared::Tiers);
	CHECK_FALSE(shared.Changed(Shared::Tiers));
	CHECK(shared.Changed(Shared::Groups));
	CHECK(shared.InForceRevision() != inForce);
	CHECK(shared.InForce().tiers == Edited().tiers);
	CHECK(shared.InForce().groups == Defaults().groups);
	for (int list = 0; list < Shared::ListCount; list++)
		shared.Keep((Shared::List)list);
	CHECK(shared.InForce() == Edited());
	CHECK_FALSE(shared.HasChanges());

	// Keeping what is in force already changes nothing.
	const unsigned int kept = shared.InForceRevision();
	shared.Keep(Shared::Groups);
	CHECK(shared.InForceRevision() == kept);
}

TEST_CASE("One thing changed in place is what giving the whole filter back with it changed is") {
	struct Edit {
		Shared::List list;
		std::function<void(Filter&)> change;
	};
	const Edit edits[] = {
		{ Shared::Groups, [](Filter& filter) { filter.groups[0].rules[0].look.pingLevel = 4; } },
		{ Shared::Groups, [](Filter& filter) { filter.groups[0].name = "Best runes"; } },
		{ Shared::NameParts, [](Filter& filter) { filter.nameParts[1].text = "Changed"; } },
		{ Shared::Tiers, [](Filter& filter) { filter.tiers[0].look.label = "%NAME%!"; } },
		// The rules that name the tier are changed with it.
		{ Shared::Tiers, [](Filter& filter) { RenameTier(filter, "T1", "Best"); } },
		{ Shared::TestItems, [](Filter& filter) { filter.testItems[0].item = "r31"; } },
	};
	for (const Edit& edit : edits) {
		Shared shared, other;
		shared.Set(Edited());
		for (int list = 0; list < Shared::ListCount; list++)
			shared.Keep((Shared::List)list);
		other.Set(Edited());
		for (int list = 0; list < Shared::ListCount; list++)
			other.Keep((Shared::List)list);

		Filter whole = Edited();
		edit.change(whole);
		const unsigned int rules = other.RulesRevision(), before = shared.RulesRevision();
		other.Set(whole);
		unsigned int seen = shared.Revision();
		const unsigned int was = seen;
		CHECK(shared.Change(edit.list, edit.change, seen));

		CHECK(shared.Get() == other.Get());
		CHECK(seen == shared.Revision());
		CHECK(seen != was);
		CHECK((shared.RulesRevision() != before) == (other.RulesRevision() != rules));
		CHECK(shared.InForce() == Edited());
		for (int list = 0; list < Shared::ListCount; list++)
			CHECK(shared.Changed((Shared::List)list) == other.Changed((Shared::List)list));

		// And the filter put back is no change at all.
		shared.Set(Edited());
		CHECK_FALSE(shared.HasChanges());
	}
}

TEST_CASE("One thing changed and put back is no longer a change") {
	Shared shared;
	shared.Set(Edited());
	for (int list = 0; list < Shared::ListCount; list++)
		shared.Keep((Shared::List)list);

	unsigned int seen = shared.Revision();
	CHECK(shared.Change(Shared::Groups,
		[](Filter& filter) { filter.groups[0].rules[0].name = "Named"; }, seen));
	CHECK(shared.Change(Shared::Groups,
		[](Filter& filter) { filter.groups[0].name = "Best runes"; }, seen));
	CHECK(shared.Change(Shared::Groups,
		[](Filter& filter) { filter.groups[0].rules[0].name.clear(); }, seen));
	CHECK(shared.Changed(Shared::Groups));
	CHECK(shared.Change(Shared::Groups,
		[](Filter& filter) { filter.groups[0].name = "Runes"; }, seen));
	CHECK_FALSE(shared.HasChanges());
}

TEST_CASE("Nothing is changed in place in a filter that has moved on") {
	Shared shared;
	shared.Set(Edited());
	unsigned int seen = shared.Revision();
	shared.Set(Defaults());
	const unsigned int stale = seen;
	CHECK_FALSE(shared.Change(Shared::Groups,
		[](Filter& filter) { filter.groups[0].name = "Changed"; }, seen));
	CHECK(seen == stale);
	CHECK(shared.Get() == Defaults());
}

TEST_CASE("A change in place is made to the filter as it was read") {
	Shared source;
	source.Set(Edited());
	std::string groups = source.ListJson(Shared::Groups), tiers = "[]";

	// The rules name a tier there is not, so they are held with none, and that is
	// what stays once one of them is changed.
	Shared read;
	read.SetListJson(Shared::Tiers, &tiers);
	read.SetListJson(Shared::Groups, &groups);
	CHECK(read.Get().groups[0].rules[0].tier.empty());
	unsigned int seen = read.Revision();
	CHECK(read.Change(Shared::Groups,
		[](Filter& filter) { filter.groups[0].name = "Best runes"; }, seen));
	read.SetListJson(Shared::Tiers, NULL);
	CHECK(read.Get().tiers == Defaults().tiers);
	CHECK(read.Get().groups[0].name == "Best runes");
	CHECK(read.Get().groups[0].rules[0].tier.empty());
}

TEST_CASE("An edit undone by hand is no longer a change") {
	Shared shared;
	Filter edited = Defaults();
	edited.tiers[0].look.pingLevel = 2;
	shared.Set(edited);
	CHECK(shared.Changed(Shared::Tiers));
	shared.Set(Defaults());
	CHECK_FALSE(shared.HasChanges());
	CHECK(shared.InForce() == Defaults());
}

TEST_CASE("A change to the items the filter is tried on is no change to its rules") {
	Shared shared;
	const unsigned int rules = shared.RulesRevision();
	Filter tried = Defaults();
	tried.testItems.push_back({ "My rune", "r30" });
	shared.Set(tried);
	CHECK(shared.Changed(Shared::TestItems));
	CHECK(shared.HasChanges());
	CHECK_FALSE(shared.RulesChanged());
	CHECK(shared.RulesRevision() == rules);

	Filter retiered = tried;
	retiered.tiers[0].look.pingLevel = 2;
	shared.Set(retiered);
	CHECK(shared.RulesChanged());
	CHECK(shared.RulesRevision() != rules);
}

TEST_CASE("What is read is in force once it is kept") {
	Shared source;
	source.Set(Edited());

	Shared read;
	for (int list = 0; list < Shared::ListCount; list++) {
		std::string text = source.ListJson((Shared::List)list);
		read.SetListJson((Shared::List)list, &text);
		read.Keep((Shared::List)list);
	}
	CHECK(read.InForce() == Edited());
	CHECK_FALSE(read.HasChanges());

	// Read back from the file, as a revert does, what was edited since.
	Filter edited = read.Get();
	edited.groups.clear();
	read.Set(edited);
	CHECK(read.Changed(Shared::Groups));
	std::string groups = source.ListJson(Shared::Groups);
	read.SetListJson(Shared::Groups, &groups);
	read.Keep(Shared::Groups);
	CHECK(read.Get() == Edited());
	CHECK_FALSE(read.HasChanges());
}

TEST_CASE("The lists can be read from the file in any order") {
	Shared source;
	Filter edited = Defaults();
	edited.tiers[0].name = "Best";
	Group group;
	group.name = "Runes";
	ItemForge::Rule rule;
	rule.condition = "RUNE>28";
	rule.tier = "Best";
	rule.sets = 0;
	group.rules.push_back(rule);
	edited.groups.push_back(group);
	source.Set(edited);

	// The rules first, naming a tier the tiers do not hold yet.
	Shared read;
	std::string groups = source.ListJson(Shared::Groups);
	std::string tiers = source.ListJson(Shared::Tiers);
	read.SetListJson(Shared::Groups, &groups);
	CHECK(read.Get().groups[0].rules[0].tier.empty());
	read.SetListJson(Shared::Tiers, &tiers);
	read.SetListJson(Shared::NameParts, NULL);
	CHECK(read.Get() == source.Get());
	CHECK(read.Get().groups[0].rules[0].tier == "Best");
}

TEST_CASE("A list the file does not hold, or holds as something else, is as it starts") {
	Shared shared;
	Filter edited = Defaults();
	edited.tiers.pop_back();
	edited.nameParts.clear();
	shared.Set(edited);

	shared.SetListJson(Shared::Tiers, NULL);
	CHECK(shared.IsDefault(Shared::Tiers));
	CHECK_FALSE(shared.IsDefault(Shared::NameParts));

	std::string broken = "{}";
	shared.SetListJson(Shared::NameParts, &broken);
	CHECK(shared.IsDefault(Shared::NameParts));
	CHECK(shared.Get() == Defaults());
}
