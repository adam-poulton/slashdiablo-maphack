#include "doctest.h"
#include <set>
#include <string>
#include "DropSounds.h"
#include "ItemForgeMatch.h"
#include "ItemTables.h"

/*
 * The sound an item makes as it drops: what the sounds are called, which one of
 * a burst of drops is made, and how a rule's sound reaches whoever makes it.
 */

using namespace DropSounds;

TEST_CASE("A sound is called by its name, or by its number where it has none") {
	CHECK(Label(0) == "None");
	CHECK(Label(242) == "Rune");
	CHECK(Label(7) == "Level up");
	CHECK(Label(4000) == "Sound 4000");
}

TEST_CASE("No sound is offered twice, and none of them is no sound") {
	std::set<unsigned int> numbers;
	std::set<std::string> labels;
	for (const Named& named : Offered()) {
		CHECK(named.number != 0);
		CHECK(numbers.insert(named.number).second);
		CHECK(labels.insert(named.label).second);
	}
	CHECK(numbers.size() > 10);
}

TEST_CASE("A drop's sound is made once its burst has had time to arrive") {
	Burst burst;
	CHECK(burst.Take(1000) == 0);

	burst.Offer(242, 3, 1000);
	CHECK(burst.Take(1000) == 0);
	CHECK(burst.Take(1000 + BurstMs - 1) == 0);
	CHECK(burst.Take(1000 + BurstMs) == 242);
	// And once only.
	CHECK(burst.Take(1000 + BurstMs + 500) == 0);
}

TEST_CASE("Of a burst of drops, the best ranked is the one heard") {
	Burst burst;
	burst.Offer(221, 5, 1000);
	burst.Offer(242, 0, 1010);
	burst.Offer(217, 2, 1020);
	// The first of two that tie.
	burst.Offer(241, 0, 1030);
	CHECK(burst.Take(1000 + BurstMs) == 242);

	// The burst is timed from its first drop, not its last.
	burst.Offer(221, 5, 2000);
	burst.Offer(217, 2, 2000 + BurstMs - 1);
	CHECK(burst.Take(2000 + BurstMs) == 217);
}

TEST_CASE("No sound is no offer, and the next burst starts afresh") {
	Burst burst;
	burst.Offer(0, 0, 1000);
	CHECK(burst.Take(5000) == 0);

	burst.Offer(221, 5, 6000);
	CHECK(burst.Take(6000 + BurstMs) == 221);
	burst.Offer(217, 9, 7000);
	CHECK(burst.Take(7000 + BurstMs) == 217);
}

TEST_CASE("A burst is timed rightly across the clock wrapping round") {
	Burst burst;
	unsigned long nearly = 0xFFFFFFFFul - 10;
	burst.Offer(242, 0, nearly);
	CHECK(burst.Take(nearly + 5) == 0);
	CHECK(burst.Take(nearly + BurstMs) == 242);
}

TEST_CASE("A rule's sound is heard only where the rule pings") {
	ItemForge::Look look;
	look.marker.icon = MapIcon::Square;
	look.sound = 242;
	look.pingLevel = 4;

	Action action = ItemForge::ActionFor(look);
	action.soundRank = 2;
	CHECK(action.sound == 242);

	ItemForge::Verdict verdict;
	verdict.claimed = true;
	verdict.look = look;

	RuleMatch heard = ItemForge::MatchFor(verdict, &action, 4);
	CHECK(heard.sound == 242);
	CHECK(heard.soundRank == 2);

	// Above the ping level in force it is neither shown nor heard.
	CHECK(ItemForge::MatchFor(verdict, &action, 3).sound == 0);

	verdict.hide = true;
	CHECK(ItemForge::MatchFor(verdict, &action, 4).sound == 0);
}

TEST_CASE("A rule ranks by the place of its tier, and after every tier with none") {
	ItemForge::Filter filter = ItemForge::Defaults();
	ItemForge::Group group;
	ItemForge::Rule third, none;
	third.condition = "rin";
	third.tier = "T3";
	third.sets = ItemForge::Sound;
	third.look.sound = 241;
	none.condition = "amu";
	none.look.sound = 205;
	none.look.marker.icon = MapIcon::Square;
	group.rules.push_back(third);
	group.rules.push_back(none);
	filter.groups.push_back(group);

	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	ItemForge::Matcher matcher(filter, settings);

	// With stats and a base to be asked about, which the name parts ask.
	struct NoStats : StatSource {
		std::vector<StatEntry> none;
		int Stat(unsigned int stat, unsigned int sub) const override { return 0; }
		const std::vector<StatEntry>& Stats() const override { return none; }
	} stats;
	ItemAttributes attrs = {};
	ItemFacts item = {};
	item.attrs = &attrs;
	item.stats = &stats;
	FilterContext context = {};
	RuleMatch match;
	ItemForge::Verdict verdict;

	item.code[0] = 'r'; item.code[1] = 'i'; item.code[2] = 'n';
	REQUIRE(matcher.Judge(item, context, 9, match, verdict));
	CHECK(match.sound == 241);
	CHECK(match.soundRank == 2);

	item.code[0] = 'a'; item.code[1] = 'm'; item.code[2] = 'u';
	REQUIRE(matcher.Judge(item, context, 9, match, verdict));
	CHECK(match.sound == 205);
	CHECK(match.soundRank == 6);
}
