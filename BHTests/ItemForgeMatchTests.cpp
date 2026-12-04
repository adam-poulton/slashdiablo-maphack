#include "doctest.h"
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

TEST_CASE("The whole filter is one piece of text that reads back as it was") {
	Shared shared;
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
	edited.nameParts.erase(edited.nameParts.begin());
	edited.testItems.push_back({ "My rune", "r30" });
	shared.Set(edited);

	Shared other;
	REQUIRE(other.SetJson(shared.Json()));
	CHECK(other.Get() == shared.Get());
	CHECK(other.Json() == shared.Json());

	// Putting it back is what a revert does.
	unsigned int revision = other.Revision();
	REQUIRE(other.SetJson(Shared().Json()));
	CHECK(other.Get() == Defaults());
	CHECK(other.Revision() != revision);

	CHECK_FALSE(other.SetJson("[]"));
	CHECK_FALSE(other.SetJson("not json"));
	CHECK(other.Get() == Defaults());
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
