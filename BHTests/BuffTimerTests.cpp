#include "doctest.h"
#include "Modules/ScreenInfo/BuffTimer.h"

/*
 * How long a buff has left, and what is written on its icon for it.
 */

using BuffTimer::Cast;
using BuffTimer::Label;
using BuffTimer::Origin;
using BuffTimer::Timers;
using BuffTimer::WarCryPoints;

static const unsigned int kOrders = 32;
static const unsigned int kShout = 26;
static const Origin kOrdersAt20(149, 20);

static Cast CastSeenAt(unsigned long long at) {
	Cast cast;
	cast.skill = 149;
	cast.level = 20;
	cast.seenAt = at;
	cast.seen = true;
	return cast;
}

// What the state has left, or -1 for one that is not timed.
static long long Left(const Timers& timers, unsigned int state, unsigned long long now) {
	unsigned long long left = 0;
	return timers.Remaining(state, now, &left) ? (long long)left : -1;
}

TEST_CASE("a state comes from a cast seen shortly before it began") {
	CHECK(BuffTimer::CameFrom(CastSeenAt(10000), 10000));
	CHECK(BuffTimer::CameFrom(CastSeenAt(10000), 10000 + BuffTimer::CastWindowMs));
}

TEST_CASE("a state does not come from a cast long over, or from no cast at all") {
	CHECK_FALSE(BuffTimer::CameFrom(CastSeenAt(10000), 10001 + BuffTimer::CastWindowMs));
	CHECK_FALSE(BuffTimer::CameFrom(Cast(), 0));
}

TEST_CASE("a state does not come from a cast seen after it began") {
	CHECK_FALSE(BuffTimer::CameFrom(CastSeenAt(10000), 9999));
}

TEST_CASE("a state whose length is known has its frames left, at 25 to the second") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);

	CHECK(Left(timers, kOrders, 1000) == 10000);
	CHECK(Left(timers, kOrders, 4000) == 7000);
}

TEST_CASE("a state that was never timed has no time left") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);

	CHECK(Left(timers, kShout, 1000) == -1);
}

TEST_CASE("a state whose time is up has none left") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);

	CHECK(Left(timers, kOrders, 11000) == -1);
	CHECK(Left(timers, kOrders, 20000) == -1);
}

TEST_CASE("a state that begins again is timed from then") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);
	timers.Begin(kOrders, 9000, 500);

	CHECK(Left(timers, kOrders, 9000) == 20000);
}

TEST_CASE("a state that begins again with nothing to time it by is no longer timed") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);
	timers.BeginUntimed(kOrders);
	CHECK(Left(timers, kOrders, 2000) == -1);

	timers.Begin(kOrders, 3000, 250);
	timers.Begin(kOrders, 4000, 0);
	CHECK(Left(timers, kOrders, 4000) == -1);

	timers.Begin(kOrders, 5000, 250);
	timers.BeginGuessed(kOrders, 6000, kOrdersAt20, 0);
	CHECK(Left(timers, kOrders, 6000) == -1);
}

TEST_CASE("a state that ended is no longer timed, and the others still are") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);
	timers.Begin(kShout, 1000, 250);
	timers.End(kOrders, 2000);

	CHECK(Left(timers, kOrders, 2000) == -1);
	CHECK(Left(timers, kShout, 2000) == 9000);

	timers.ForgetStates();
	CHECK(Left(timers, kShout, 2000) == -1);
}

TEST_CASE("a state whose length is a guess is timed by its frames") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);

	CHECK(Left(timers, kOrders, 1000) == 10000);
}

TEST_CASE("once one has run out, the next from the same origin lasts as long") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	// The caster's other skills made it last 15 seconds, not the 10 it comes to.
	timers.End(kOrders, 16000);
	timers.Settle(16000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 15000);
}

TEST_CASE("what was learned is of one skill at one level") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 16000);
	timers.Settle(16000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, Origin(149, 21), 275);
	CHECK(Left(timers, kOrders, 20000) == 11000);
}

TEST_CASE("what was learned outlasts the game it was learned in") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 16000);
	timers.Settle(16000 + BuffTimer::SettleMs, true);
	timers.ForgetStates();

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 15000);
}

TEST_CASE("the last one watched to its end is the one that counts") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 16000);
	timers.Settle(16000 + BuffTimer::SettleMs, true);
	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	timers.End(kOrders, 32000);
	timers.Settle(32000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 40000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 40000) == 12000);
}

TEST_CASE("one that was given again part way through is measured from then") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.BeginGuessed(kOrders, 9000, kOrdersAt20, 250);
	timers.End(kOrders, 24000);
	timers.Settle(24000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 30000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 30000) == 15000);
}

TEST_CASE("nothing is learned from a state the player died under") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 5000);
	// Word of the death comes after word of the states it ended.
	timers.Settle(5040, false);
	timers.Settle(5000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 10000);
}

TEST_CASE("nothing is learned until the player has outlived the state") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 16000);
	timers.Settle(16000 + BuffTimer::SettleMs - 1, true);

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 10000);
}

TEST_CASE("nothing is learned from a state that another replaced") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 4000);
	timers.NewState(4000);
	timers.Settle(4000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 10000);
}

TEST_CASE("nor when word of the one replacing it came first") {
	Timers timers;
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.NewState(4000);
	timers.End(kOrders, 4040);
	timers.Settle(4040 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 10000);
}

TEST_CASE("a new state long before the end did not replace it") {
	Timers timers;
	timers.NewState(1000);
	timers.BeginGuessed(kOrders, 1000, kOrdersAt20, 250);
	timers.End(kOrders, 16000);
	timers.Settle(16000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, kOrdersAt20, 250);
	CHECK(Left(timers, kOrders, 20000) == 15000);
}

TEST_CASE("nothing is learned from a state whose length was known") {
	Timers timers;
	timers.Begin(kOrders, 1000, 250);
	timers.End(kOrders, 5000);
	timers.Settle(5000 + BuffTimer::SettleMs, true);

	timers.BeginGuessed(kOrders, 20000, Origin(), 250);
	CHECK(Left(timers, kOrders, 20000) == 10000);
}

TEST_CASE("a barbarian too low for a war cry is taken to have no points in it") {
	const WarCryPoints novice = BuffTimer::AssumedWarCries(1, 0);
	CHECK(novice.shout == 0);
	CHECK(novice.battleOrders == 0);
	CHECK(novice.battleCommand == 0);

	const WarCryPoints shouter = BuffTimer::AssumedWarCries(6, 0);
	CHECK(shouter.shout == 1);
	CHECK(shouter.battleOrders == 0);

	const WarCryPoints beforeOrders = BuffTimer::AssumedWarCries(23, 0);
	CHECK(beforeOrders.shout == 18);
	CHECK(beforeOrders.battleOrders == 0);
	CHECK(beforeOrders.battleCommand == 0);
}

TEST_CASE("each war cry is taken to have a point for every level it has been open") {
	const WarCryPoints opened = BuffTimer::AssumedWarCries(24, 0);
	CHECK(opened.battleOrders == 1);
	CHECK(opened.shout == 19);
	CHECK(opened.battleCommand == 0);

	const WarCryPoints thirty = BuffTimer::AssumedWarCries(30, 0);
	CHECK(thirty.battleOrders == 7);
	CHECK(thirty.shout == 20);
	CHECK(thirty.battleCommand == 1);
}

TEST_CASE("the points run out on Battle Command, which comes last") {
	// 42 points from levels: one in Howl, twenty in each of the first two.
	const WarCryPoints fortyThree = BuffTimer::AssumedWarCries(43, 0);
	CHECK(fortyThree.battleOrders == 20);
	CHECK(fortyThree.shout == 20);
	CHECK(fortyThree.battleCommand == 1);

	CHECK(BuffTimer::AssumedWarCries(50, 0).battleCommand == 8);
	CHECK(BuffTimer::AssumedWarCries(61, 0).battleCommand == 19);
}

TEST_CASE("from level 62 a barbarian is taken to have all three war cries full") {
	for (int level : { 62, 80, 99 }) {
		const WarCryPoints full = BuffTimer::AssumedWarCries(level, 0);
		CHECK(full.battleOrders == 20);
		CHECK(full.shout == 20);
		CHECK(full.battleCommand == 20);
	}
}

TEST_CASE("a barbarian in nightmare is taken to have the points of the quests of normal") {
	// 42 points from levels and 4 from quests: one in Howl, twenty in each of the first two.
	const WarCryPoints fortyThree = BuffTimer::AssumedWarCries(43, 1);
	CHECK(fortyThree.battleOrders == 20);
	CHECK(fortyThree.shout == 20);
	CHECK(fortyThree.battleCommand == 5);

	CHECK(BuffTimer::AssumedWarCries(57, 1).battleCommand == 19);
	CHECK(BuffTimer::AssumedWarCries(58, 1).battleCommand == 20);
}

TEST_CASE("one in hell is taken to have those of nightmare as well") {
	CHECK(BuffTimer::AssumedWarCries(43, 2).battleCommand == 9);
	CHECK(BuffTimer::AssumedWarCries(53, 2).battleCommand == 19);
	CHECK(BuffTimer::AssumedWarCries(54, 2).battleCommand == 20);
}

TEST_CASE("points from quests go no further than a war cry has been open") {
	const WarCryPoints opened = BuffTimer::AssumedWarCries(24, 2);
	CHECK(opened.battleOrders == 1);
	CHECK(opened.shout == 19);
	CHECK(opened.battleCommand == 0);

	CHECK(BuffTimer::AssumedWarCries(30, 2).battleCommand == 1);
}

static std::vector<WarCryPoints> Barbarians(std::initializer_list<int> levels) {
	std::vector<WarCryPoints> all;
	for (int level : levels)
		all.push_back(BuffTimer::AssumedWarCries(level, 0));
	return all;
}

TEST_CASE("a war cry lasts longer for the points its giver has in the other two") {
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 30, Barbarians({ 90 })) == 40);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::Shout, 25, Barbarians({ 90 })) == 40);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleCommand, 22, Barbarians({ 90 })) == 40);
	// Battle Orders 7, so Shout 20 and Battle Command 1.
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 9, Barbarians({ 30 })) == 21);
}

TEST_CASE("a war cry with no barbarian to have given it came from an item") {
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 9, {}) == 0);
}

TEST_CASE("a war cry below the points a barbarian has in it came from an item") {
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 9, Barbarians({ 90 })) == 0);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 20, Barbarians({ 90 })) == 40);
}

TEST_CASE("a barbarian with no points in a war cry did not give it") {
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 5, Barbarians({ 20 })) == 0);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleCommand, 3, Barbarians({ 29 })) == 0);
}

TEST_CASE("of two barbarians, the war cry is from the one with the most points in it that it allows") {
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 30, Barbarians({ 30, 90 })) == 40);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 30, Barbarians({ 90, 30 })) == 40);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 12, Barbarians({ 90, 30 })) == 21);
}

TEST_CASE("of two with as many points in it, from the one it lasts less long for") {
	// Both have Battle Orders full. At 45 Battle Command has 3 points, at 90 it has 20.
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 30, Barbarians({ 90, 45 })) == 23);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 30, Barbarians({ 45, 90 })) == 23);
}

TEST_CASE("a giver's points are taken as they are given") {
	// Battle Orders full, Shout 5, Battle Command 1.
	CHECK(BuffTimer::GiverSynergy(BuffTimer::BattleOrders, 30, { WarCryPoints(5, 20, 1) }) == 6);
	CHECK(BuffTimer::GiverSynergy(BuffTimer::Shout, 30, { WarCryPoints(5, 20, 1) }) == 21);
}

TEST_CASE("the last minute is written in seconds, each until it is wholly gone") {
	CHECK(Label(59000) == "59");
	CHECK(Label(58001) == "59");
	CHECK(Label(1000) == "1");
	CHECK(Label(1) == "1");
}

TEST_CASE("under ten minutes is written in minutes and seconds") {
	CHECK(Label(60000) == "1:00");
	CHECK(Label(59001) == "1:00");
	CHECK(Label(65000) == "1:05");
	CHECK(Label(599000) == "9:59");
}

TEST_CASE("ten minutes and over is written in whole minutes") {
	CHECK(Label(599001) == "10m");
	CHECK(Label(600000) == "10m");
	CHECK(Label(2544000) == "42m");
}
