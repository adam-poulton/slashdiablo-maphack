#include "doctest.h"
#include <string>
#include <vector>
#include "PropertyStats.h"
#include "StatDescriptions.h"
#include "StringUtil.h"
#include "TableFixture.h"
#include "TableReader.h"

/*
 * The one path from a list of properties to the lines a player reads and to the
 * totals those properties come to.
 *
 * The lines are asserted whole, as the player reads them, because the line is
 * what the game shows. The totals are asserted as the numbers they are, since
 * nothing reading them cares how they were worded.
 */

using PropertyStats::Property;

namespace {

// Properties are numbered prop1..prop12 in UniqueItems.txt, each with its
// parameter and its range beside it.
const int kUniqueProperties = 12;

std::vector<Property> UniqueProperties(const std::string& index) {
	TableFixture::Load();
	JSONObject* entry = Tables::UniqueItems.findEntry("index", index);
	REQUIRE_MESSAGE(entry != NULL, "not in the fixture: " << index);

	std::vector<Property> properties;
	for (int n = 1; n <= kUniqueProperties; n++) {
		std::string suffix = std::to_string(n);
		Property property;
		property.code = Trim(entry->getString("prop" + suffix));
		if (property.code.length() == 0)
			continue;
		property.param = Trim(entry->getString("par" + suffix));
		property.min = atoi(entry->getString("min" + suffix).c_str());
		property.max = atoi(entry->getString("max" + suffix).c_str());
		properties.push_back(property);
	}
	return properties;
}

Property Make(const std::string& code, int min, int max, int itemCount) {
	TableFixture::Load();
	Property property;
	property.code = code;
	property.min = min;
	property.max = max;
	property.itemCount = itemCount;
	return property;
}

}  // namespace

TEST_CASE("a property list reads as the game words it") {
	std::vector<std::string> lines =
		PropertyStats::Lines(UniqueProperties("Skin of the Vipermagi"));
	CHECK(lines == std::vector<std::string>({
		"+1 to All Skills",
		"+30% Faster Cast Rate",
		"+120% Enhanced Defense",
		"All Resistances +20-35",
		"Magic Damage Reduced by 9-13",
	}));
}

TEST_CASE("charges a property names outright are the charges it grants") {
	const StatDescriptions::ChargeRange charges = StatDescriptions::ChargesFor(30, 21, 30, 20);
	CHECK(charges.levelLow == 21);
	CHECK(charges.levelHigh == 21);
	CHECK(charges.chargesLow == 30);
	CHECK(charges.chargesHigh == 30);
}

TEST_CASE("charges left to the item span what its levels come to") {
	SUBCASE("a level below zero is roughly the level reached on an item of 99") {
		// Freezing Arrow asks for level 30, which leaves 69 item levels: a
		// level for each 34 of them, and an eighth more charges with each.
		const StatDescriptions::ChargeRange charges = StatDescriptions::ChargesFor(-20, -2, 30, 20);
		CHECK(charges.levelLow == 1);
		CHECK(charges.levelHigh == 2);
		CHECK(charges.chargesLow == 22);
		CHECK(charges.chargesHigh == 25);
	}

	SUBCASE("a level of zero is one for every four item levels, up to the skill's most") {
		CHECK(StatDescriptions::ChargesFor(10, 0, 30, 20).levelHigh == 18);
		CHECK(StatDescriptions::ChargesFor(10, 0, 1, 20).levelHigh == 20);
		// A skill with no most of its own is held to twenty.
		CHECK(StatDescriptions::ChargesFor(10, 0, 1, 0).levelHigh == 20);
	}

	SUBCASE("no charges named are five, and there are never more than 255") {
		CHECK(StatDescriptions::ChargesFor(0, 3, 30, 20).chargesLow == 5);
		CHECK(StatDescriptions::ChargesFor(-250, -20, 1, 20).chargesHigh == 255);
	}

	SUBCASE("a skill asking for more than any item level is still level one") {
		const StatDescriptions::ChargeRange charges = StatDescriptions::ChargesFor(-20, -3, 120, 20);
		CHECK(charges.levelLow == 1);
		CHECK(charges.levelHigh == 1);
	}
}

TEST_CASE("a line of charges left to the item says the span of them") {
	// The suffix "of Teleportation" as amulets and circlets roll it.
	Property charged = Make("charged", -20, -3, 0);
	charged.param = "54";
	CHECK(PropertyStats::Lines({ charged }) ==
		std::vector<std::string>({ "Level 1-3 Teleport (22-27 Charges)" }));

	charged.min = 33;
	charged.max = 1;
	CHECK(PropertyStats::Lines({ charged }) ==
		std::vector<std::string>({ "Level 1 Teleport (33/33 Charges)" }));
}

TEST_CASE("a property list adds up to the totals it grants") {
	std::vector<StatDescriptions::StatTotal> totals =
		PropertyStats::Totals(UniqueProperties("Mara's Kaleidoscope"));

	int low = 0, high = 0;
	StatDescriptions::TotalFor(totals, "fireresist", low, high);
	CHECK(low == 20);
	CHECK(high == 30);
	StatDescriptions::TotalFor(totals, "strength", low, high);
	CHECK(low == 5);
	CHECK(high == 5);
	// A stat nothing on the amulet grants comes back as nothing.
	StatDescriptions::TotalFor(totals, "armorclass", low, high);
	CHECK(low == 0);
	CHECK(high == 0);
}

TEST_CASE("each half of a damage line is the whole of what it grants") {
	std::vector<Property> properties;
	properties.push_back(Make("dmg-fire", 10, 40, 0));
	std::vector<StatDescriptions::StatTotal> totals = PropertyStats::Totals(properties);

	// The row's ten and forty are the two ends of one line, not a range either
	// end rolls in.
	int low = 0, high = 0;
	StatDescriptions::TotalFor(totals, "firemindam", low, high);
	CHECK(low == 10);
	CHECK(high == 10);
	StatDescriptions::TotalFor(totals, "firemaxdam", low, high);
	CHECK(low == 40);
	CHECK(high == 40);

	// The line the same property reads as, which is where the two ends meet.
	CHECK(PropertyStats::Lines(properties) ==
		std::vector<std::string>({ "+10-40 Fire Damage" }));
}

TEST_CASE("what the totals leave out is left out, not guessed at") {
	SUBCASE("poison damage, which is held per frame in 256ths") {
		std::vector<Property> properties;
		Property poison = Make("dmg-pois", 50, 150, 0);
		poison.param = "125";
		properties.push_back(poison);
		std::vector<StatDescriptions::StatTotal> totals = PropertyStats::Totals(properties);

		int low = 0, high = 0;
		CHECK_FALSE(StatDescriptions::TotalFor(totals, "poisonmindam", low, high));
		CHECK_FALSE(StatDescriptions::TotalFor(totals, "poisonmaxdam", low, high));
	}

	SUBCASE("an amount granted per character level") {
		std::vector<Property> properties;
		Property perLevel = Make("hp/lvl", 0, 0, 0);
		perLevel.param = "12";
		properties.push_back(perLevel);

		int low = 0, high = 0;
		CHECK_FALSE(StatDescriptions::TotalFor(
			PropertyStats::Totals(properties), "maxhp", low, high));
	}
}

TEST_CASE("bonuses given as ready made text follow the worded ones") {
	std::vector<Property> properties;
	properties.push_back(Make("str", 5, 5, 0));

	std::vector<std::string> lines = PropertyStats::Lines(properties,
		{ "0.3% Deadly Strike (Based on Character Level)" });
	CHECK(lines == std::vector<std::string>({
		"+5 to Strength",
		"0.3% Deadly Strike (Based on Character Level)",
	}));
}

TEST_CASE("a count at a time tags each line with the pieces it asks for") {
	std::vector<Property> properties;
	properties.push_back(Make("str", 10, 10, 2));
	properties.push_back(Make("dex", 10, 10, 3));

	CHECK(PropertyStats::CountedLines(properties) == std::vector<std::string>({
		"+10 to Strength (2 Items)",
		"+10 to Dexterity (3 Items)",
	}));
}

TEST_CASE("a count at a time adds up only within its own count") {
	// Both grant strength, so one pass over the two would say +30 once.
	std::vector<Property> properties;
	properties.push_back(Make("str", 20, 20, 4));
	properties.push_back(Make("str", 10, 10, 2));

	CHECK(PropertyStats::CountedLines(properties) == std::vector<std::string>({
		"+10 to Strength (2 Items)",
		"+20 to Strength (4 Items)",
	}));
}

TEST_CASE("a count at a time leaves out what no count unlocks") {
	std::vector<Property> properties;
	properties.push_back(Make("str", 10, 10, 0));
	CHECK(PropertyStats::CountedLines(properties).empty());
}
