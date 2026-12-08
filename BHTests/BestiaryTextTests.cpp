#include "doctest.h"
#include <string>
#include "Modules/Codex/BestiaryText.h"

/*
 * How the codex writes the bestiary's figures and reads the area levels a
 * player asks for.
 */

using namespace Bestiary;
using namespace BestiaryText;

TEST_CASE("A figure is written once, and a range by both of its ends") {
	CHECK(Figures(Range(278, 278)) == "278");
	CHECK(Figures(Range(13094, 16070)) == "13,094-16,070");
	CHECK(Figures(Range(0, 0)) == "0");
}

TEST_CASE("A range too long for a list is written in thousands") {
	CHECK(BriefFigures(Range(13094, 16070)) == "13,094-16,070");
	CHECK(BriefFigures(Range(948100, 948100)) == "948,100");
	CHECK(BriefFigures(Range(102592, 128240)) == "103k-128k");
	CHECK(BriefFigures(Range(35656, 140112)) == "36k-140k");
	CHECK(BriefFigures(Range(650000, 1250499)) == "650k-1,250k");
}

TEST_CASE("An end of the area levels that is not a number above zero is no limit") {
	CHECK(ReadSpan("", "") == LevelSpan());
	CHECK(ReadSpan("80", "85") == LevelSpan(80, 85));
	CHECK(ReadSpan(" 80 ", "") == LevelSpan(80, 0));
	CHECK(ReadSpan("0", "85") == LevelSpan(0, 85));
	CHECK(ReadSpan("8o", "-3") == LevelSpan());
	CHECK(ReadSpan("99999", "85") == LevelSpan(0, 85));
	CHECK_FALSE(ReadSpan("x", "").IsSet());
}

TEST_CASE("The area levels asked for hold the levels between their ends") {
	CHECK(LevelSpan(80, 85).Holds(80));
	CHECK(LevelSpan(80, 85).Holds(85));
	CHECK_FALSE(LevelSpan(80, 85).Holds(79));
	CHECK_FALSE(LevelSpan(80, 85).Holds(86));
	CHECK(LevelSpan(80, 0).Holds(99));
	CHECK_FALSE(LevelSpan(80, 0).Holds(79));
	CHECK(LevelSpan(0, 30).Holds(1));
	CHECK_FALSE(LevelSpan(0, 30).Holds(31));
}

TEST_CASE("A town is listed only while no area level is asked for") {
	CHECK(LevelSpan().Holds(0));
	CHECK_FALSE(LevelSpan(0, 30).Holds(0));
	CHECK_FALSE(LevelSpan(1, 0).Holds(0));
}

TEST_CASE("The area levels asked for are said in words") {
	CHECK(Describe(LevelSpan()) == "");
	CHECK(Describe(LevelSpan(80, 85)) == "level 80 to 85");
	CHECK(Describe(LevelSpan(80, 0)) == "level 80 and above");
	CHECK(Describe(LevelSpan(0, 85)) == "level 85 and below");
	CHECK(Describe(LevelSpan(85, 85)) == "level 85");
}

TEST_CASE("What a monster is follows its kind and its type") {
	Monster monster;
	monster.kind = SuperUnique;
	monster.demon = true;
	CHECK(KindLine(monster) == "Super unique - Demon");

	monster.kind = Base;
	monster.demon = false;
	monster.undead = true;
	CHECK(KindLine(monster) == "Monster - Undead");

	monster.undead = false;
	monster.kind = Boss;
	CHECK(KindLine(monster) == "Boss");
}

TEST_CASE("Damage is said once for each attack that differs") {
	Monster monster;
	Form& form = monster.forms[Hell];
	CHECK(Attacks(monster, Hell, 1).empty());

	form.damage[0] = Range(12, 18);
	form.damage[1] = Range(12, 18);
	CHECK(Attacks(monster, Hell, 1) == std::vector<Fact>{ { "Damage", "12-18" } });

	form.damage[1] = Range(20, 30);
	CHECK(Attacks(monster, Hell, 1) ==
		std::vector<Fact>{ { "Damage", "12-18" }, { "Second attack", "20-30" } });
	// A sixteenth more for each of the seven other players.
	CHECK(Attacks(monster, Hell, 8) ==
		std::vector<Fact>{ { "Damage", "17-25" }, { "Second attack", "28-43" } });

	form.damage[0] = Range(0, 0);
	CHECK(Attacks(monster, Hell, 1) == std::vector<Fact>{ { "Second attack", "20-30" } });
}

TEST_CASE("An attack is followed by what it adds, and the spells come last") {
	Monster monster;
	monster.ranged[1] = true;
	Form& form = monster.forms[Hell];
	form.damage[0] = Range(16, 32);
	form.damage[1] = Range(16, 32);
	form.thrown[1] = Range(2, 4);

	Extra spell;
	spell.element = Lightning;
	spell.damage = Range(15, 390);
	form.extras.push_back(spell);
	Extra cold;
	cold.kind = Extra::OnHit;
	cold.element = Cold;
	cold.damage = Range(16, 32);
	cold.chance = 55;
	cold.grows = true;
	form.extras.push_back(cold);
	Extra poison;
	poison.kind = Extra::OnHit;
	poison.attack = 1;
	poison.element = Poison;
	poison.chance = 30;
	form.extras.push_back(poison);
	Extra cloud;
	cloud.element = Poison;
	cloud.damage = Range(137, 137);
	cloud.seconds = 16;
	form.extras.push_back(cloud);
	Extra plain;
	plain.damage = Range(108, 112);
	form.extras.push_back(plain);

	CHECK(Attacks(monster, Hell, 1) == std::vector<Fact>{
		{ "Damage", "16-32" }, { "Cold on hit", "16-32 (55%)" },
		{ "Second attack", "18-36 ranged" }, { "Poison, second attack", "30% of hits" },
		{ "Lightning spell", "15-390" }, { "Poison spell", "137 over 16s" },
		{ "Physical spell", "108-112" } });

	// More players add to an attack and to what it adds, and not to what a
	// missile or a spell does of itself.
	CHECK(Attacks(monster, Hell, 8) == std::vector<Fact>{
		{ "Damage", "23-46" }, { "Cold on hit", "23-46 (55%)" },
		{ "Second attack", "25-50 ranged" }, { "Poison, second attack", "30% of hits" },
		{ "Lightning spell", "15-390" }, { "Poison spell", "137 over 16s" },
		{ "Physical spell", "108-112" } });
}

TEST_CASE("A super unique is given more modifiers at random above Normal") {
	Monster unique;
	unique.superUnique = 3;
	CHECK(RandomModifiers(unique, Normal) == "");
	CHECK(RandomModifiers(unique, Nightmare) == "One modifier at random");
	CHECK(RandomModifiers(unique, Hell) == "Two modifiers at random");

	unique.modifiers.push_back("Fire Enchanted");
	CHECK(RandomModifiers(unique, Nightmare) == "and one more at random");
	CHECK(RandomModifiers(unique, Hell) == "and two more at random");

	Monster plain;
	CHECK(RandomModifiers(plain, Hell) == "");
}

TEST_CASE("A monster is listed where it is found, and everywhere where nothing places it") {
	Monster placed;
	placed.forms[Nightmare].found.push_back(Sighting());
	CHECK_FALSE(Listed(placed, Normal));
	CHECK(Listed(placed, Nightmare));
	CHECK_FALSE(Listed(placed, Hell));

	Monster unplaced;
	CHECK(Listed(unplaced, Normal));
	CHECK(Listed(unplaced, Hell));
}
