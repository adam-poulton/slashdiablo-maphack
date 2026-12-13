#include "doctest.h"
#include <vector>
#include "Constants.h"
#include "Modules/Item/TooltipStatRange.h"

/*
 * The range printed beside a tooltip line. The game sums one stat from every
 * stat list on the item into one line, so the range one source rolled from
 * says what the line can hold only once the others are added to it.
 */

using TooltipStatRange::Range;
using TooltipStatRange::StatSource;

namespace {

bool Same(Range a, Range b) {
	return a.low == b.low && a.high == b.high;
}

// What "dmg%" grants: the game keeps it as both halves of enhanced damage.
StatSource EnhancedDamage(int value) {
	return { { STAT_ENHANCEDMINIMUMDAMAGE, 0, value },
		{ STAT_ENHANCEDMAXIMUMDAMAGE, 0, value } };
}

// The parameter a record's property gives its stat, or -1 where the property
// rolls the parameter itself.
int ParamOf(int func, int par, int val) {
	int param;
	return TooltipStatRange::StatParam(func, par, val, param) ? param : -1;
}

}  // namespace

// Call to Arms rolls 200-240% in Runes.txt, and its Ohm gives 50% more.
TEST_CASE("Call to Arms adds Ohm's enhanced damage to its own roll") {
	StatSource ownList;
	StatSource ohm = EnhancedDamage(50);
	Range shown = TooltipStatRange::Shown({ 200, 240 }, { ownList, ohm },
		STAT_ENHANCEDMINIMUMDAMAGE, 0);
	CHECK(Same(shown, { 250, 290 }));
}

TEST_CASE("a superior base adds its rolled bonus to the runeword's range") {
	StatSource superior = EnhancedDamage(15);
	StatSource ohm = EnhancedDamage(50);
	Range shown = TooltipStatRange::Shown({ 200, 240 }, { superior, ohm },
		STAT_ENHANCEDMINIMUMDAMAGE, 0);
	CHECK(Same(shown, { 265, 305 }));
}

TEST_CASE("superior armour adds its enhanced defense to a runeword's") {
	StatSource superior = { { STAT_ENHANCEDDEFENSE, 0, 12 } };
	Range shown = TooltipStatRange::Shown({ 150, 200 }, { superior },
		STAT_ENHANCEDDEFENSE, 0);
	CHECK(Same(shown, { 162, 212 }));
}

// A superior weapon rolls 5-15% in QualityItems.txt, from its own stat list.
TEST_CASE("a superior weapon adds its sockets to its own roll") {
	StatSource superior = EnhancedDamage(12);
	CHECK(TooltipStatRange::Holds(superior, STAT_ENHANCEDMINIMUMDAMAGE, 0));
	StatSource jewel = EnhancedDamage(30);
	Range shown = TooltipStatRange::Shown({ 5, 15 }, { jewel },
		STAT_ENHANCEDMINIMUMDAMAGE, 0);
	CHECK(Same(shown, { 35, 45 }));
}

TEST_CASE("superior armour with nothing socketed shows its own roll") {
	StatSource superior = { { STAT_ENHANCEDDEFENSE, 0, 9 } };
	CHECK(TooltipStatRange::Holds(superior, STAT_ENHANCEDDEFENSE, 0));
	Range shown = TooltipStatRange::Shown({ 5, 15 }, {}, STAT_ENHANCEDDEFENSE, 0);
	CHECK(Same(shown, { 5, 15 }));
}

TEST_CASE("every socketed item adds what it gives") {
	StatSource jewel = EnhancedDamage(40);
	Range shown = TooltipStatRange::Shown({ 150, 200 }, { jewel, jewel, jewel },
		STAT_ENHANCEDMINIMUMDAMAGE, 0);
	CHECK(Same(shown, { 270, 320 }));
}

TEST_CASE("a source holding other stats leaves the range alone") {
	StatSource ral = { { STAT_FIRERESIST, 0, 30 } };
	Range shown = TooltipStatRange::Shown({ 150, 200 }, { ral },
		STAT_ENHANCEDMINIMUMDAMAGE, 0);
	CHECK(Same(shown, { 150, 200 }));
}

TEST_CASE("a stat about a different skill is a different line") {
	const unsigned short teleport = 54;
	const unsigned short frozenOrb = 64;
	StatSource charm = { { STAT_SINGLESKILL, teleport, 1 } };
	Range other = TooltipStatRange::Shown({ 1, 3 }, { charm },
		STAT_SINGLESKILL, frozenOrb);
	Range same = TooltipStatRange::Shown({ 1, 3 }, { charm },
		STAT_SINGLESKILL, teleport);
	CHECK(Same(other, { 1, 3 }));
	CHECK(Same(same, { 2, 4 }));
}

TEST_CASE("a source taking some of the stat away lowers the range") {
	StatSource jewel = { { STAT_REDUCEDREQUIREMENTS, 0, -15 } };
	Range shown = TooltipStatRange::Shown({ -30, -20 }, { jewel },
		STAT_REDUCEDREQUIREMENTS, 0);
	CHECK(Same(shown, { -45, -35 }));
}

TEST_CASE("a line holds a rolled range only where the rolled source gave it") {
	// A rare with no enhanced damage of its own and a jewel that has some.
	StatSource rare = { { STAT_FIRERESIST, 0, 20 } };
	CHECK_FALSE(TooltipStatRange::Holds(rare, STAT_ENHANCEDMINIMUMDAMAGE, 0));
	CHECK(TooltipStatRange::Holds(rare, STAT_FIRERESIST, 0));
	CHECK_FALSE(TooltipStatRange::Holds(rare, STAT_FIRERESIST, 1));
}

TEST_CASE("a per-level stat is printed at the character's level") {
	// 1.5 life a level is kept as 12 eighths.
	Range shown = TooltipStatRange::AtLevel({ 8, 12 }, 90);
	CHECK(Same(shown, { 90, 135 }));
	CHECK(Same(TooltipStatRange::AtLevel({ 1, 3 }, 7), { 0, 2 }));
}

// Death's Web rolls "skilltab 7, 1-2": Poison and Bone Skills, the necromancer's
// second tab. The game keeps it as class 2, tab 1.
TEST_CASE("a skill tab's stat holds its class above the tab") {
	CHECK(ParamOf(10, 7, 0) == 2 * 8 + 1);
	CHECK(ParamOf(10, 0, 0) == 0);
	CHECK(ParamOf(10, 20, 0) == 6 * 8 + 2);
}

// Eschuta's Temper rolls "sor, 1-3" with no parameter of its own; "sor" is
// func 21 with val1 1 in Properties.txt.
TEST_CASE("a class's skills take the class from the property's value") {
	CHECK(ParamOf(21, 0, 1) == 1);
	CHECK(ParamOf(21, 0, 5) == 5);
}

// The Hellfire Torch's "randclassskill, 0-6" picks the class, and Ormus' Robes'
// "skill-rand 3, 36-60" picks the skill: neither range is an amount.
TEST_CASE("a property that rolls which skill or class has no range to show") {
	CHECK(ParamOf(36, 0, 3) == -1);
	CHECK(ParamOf(12, 3, 0) == -1);
}

TEST_CASE("other properties keep the record's parameter") {
	CHECK(ParamOf(1, 0, 0) == 0);
	CHECK(ParamOf(22, 74, 0) == 74);
}
