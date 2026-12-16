#include "doctest.h"
#include <fstream>
#include <regex>
#include <set>
#include <string>
#include <vector>
#include "GameStats.h"
#include "StringUtil.h"
#include "TableFixture.h"

/*
 * The game's stats by what they are called, over its own ItemStatCost.txt.
 */

using GameStats::OfCharacter;
using GameStats::OfItem;
using LabelTokens::StatEntry;

namespace {
	std::vector<int> Numbers(const std::string& typed, GameStats::Holder holder) {
		std::vector<int> numbers;
		for (const StatEntry* each : GameStats::Matching(typed, holder))
			numbers.push_back(each->number);
		return numbers;
	}

	bool Has(const std::vector<int>& numbers, int number) {
		for (int each : numbers)
			if (each == number)
				return true;
		return false;
	}
}

TEST_CASE("A stat is called by the game's words for it, and no two alike") {
	TableFixture::Load();
	CHECK(GameStats::Label(0) == "Strength");
	CHECK(GameStats::Label(39) == "Fire Resist");
	CHECK(GameStats::Label(9999) == "");
	CHECK(GameStats::All().size() == 359);

	std::set<std::string> labels;
	for (const StatEntry& each : GameStats::All())
		CHECK_MESSAGE(labels.insert(ToLower(each.label)).second, each.label);
}

TEST_CASE("What the tables word alike is told apart by how it is granted") {
	TableFixture::Load();
	CHECK(GameStats::Label(220) == "Strength per 8 levels");
	CHECK(GameStats::Label(224) == "Attack Rating per 2 levels");
	CHECK(GameStats::Label(274) == "Strength by time of day");
	CHECK(GameStats::Label(23) == "Minimum Two-Handed Damage");
	CHECK(GameStats::Label(333) == "Enemy Fire Resistance %");
}

TEST_CASE("Typing finds the stats an item or a character can have") {
	TableFixture::Load();
	CHECK(Numbers("strength", OfItem) == std::vector<int>({ 0, 220 }));
	CHECK(Numbers("strength", OfCharacter) == std::vector<int>({ 0 }));
	CHECK(Numbers("unspent", OfCharacter) == std::vector<int>({ 5, 4 }));
	CHECK(Numbers("unspent", OfItem).empty());
	CHECK(Has(Numbers("", OfItem), 194));
	CHECK_FALSE(Has(Numbers("", OfCharacter), 194));

	// What players call a stat finds it, whatever the game calls it.
	CHECK(Numbers("leech", OfItem) == std::vector<int>({ 60, 62 }));
	CHECK(Numbers("magic find", OfItem) == std::vector<int>({ 80, 240 }));
}

TEST_CASE("A stat a number alone does not ask about is found by its number only") {
	TableFixture::Load();
	// A chance to cast on striking is held for each skill, and nothing in the
	// game words the last.
	for (int number : { 198, 107, 204, 181 }) {
		CHECK_FALSE(Has(Numbers("", OfItem), number));
		CHECK(Has(Numbers(std::to_string(number), OfItem), number));
	}
}

TEST_CASE("Life, mana and stamina are held at 256 for each point") {
	TableFixture::Load();
	for (int number : { 6, 7, 8, 9, 10, 11, 216, 217 })
		CHECK(GameStats::Scale(number) == 256);
	CHECK(GameStats::Scale(0) == 1);
	CHECK(GameStats::Scale(9999) == 1);
}

TEST_CASE("Every numbered stat a shipped rule asks about can be picked by name") {
	TableFixture::Load();
	std::ifstream file("Packaging/BH.cfg");
	REQUIRE(file.is_open());
	const std::vector<int> offered = Numbers("", OfItem);
	const std::regex numbered("\\bSTAT([0-9]+)");
	unsigned int asked = 0;
	std::string line;
	while (std::getline(file, line)) {
		for (std::sregex_iterator each(line.begin(), line.end(), numbered), end; each != end; ++each) {
			asked++;
			CHECK_MESSAGE(Has(offered, std::stoi((*each)[1])), (*each)[0].str());
		}
	}
	CHECK(asked > 0);
}
