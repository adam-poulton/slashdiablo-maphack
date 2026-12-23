#include "doctest.h"
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../BH/Constants.h"
#include "../BH/ItemTables.h"
#include "BaseFixture.h"
#include "ConditionRows.h"
#include "ItemFilter.h"
#include "ItemForgeCodec.h"
#include "ItemSample.h"
#include "RuleFixture.h"
#include "TestItems.h"

/*
 * The items the Forge tries a filter on, put to the filter BH ships with.
 */

using BaseFixture::Bases;
using BaseFixture::LookUp;

namespace {

// The lines of the shipped filter that name an item.
const std::vector<Rule*>& ShippedNames() {
	static RuleList rules;
	static std::vector<Rule*> naming;
	if (!naming.empty())
		return naming;

	rules.AddShipped();
	for (Rule* rule : rules.Rules())
		if (PlaceRule(*rule).name)
			naming.push_back(rule);
	REQUIRE(naming.size() > 1000);
	return naming;
}

// The tier the shipped filter's label puts an item in, 0 for none.
int TierOf(const std::string& item) {
	ItemSample::Sample sample(ConditionRows::Read(item), LookUp);
	REQUIRE_MESSAGE(sample.Known(), item);
	std::vector<const Action*> named = MatchingActions(ShippedNames(), sample.Facts(),
		sample.Context(), PING_LEVEL_ALL);
	if (named.empty())
		return 0;
	const std::string& label = named.back()->name;
	for (int tier = 1; tier <= 9; tier++)
		if (label.find("T" + std::to_string(tier)) != std::string::npos)
			return tier;
	return 0;
}

}  // namespace

TEST_CASE("Every preset is of a tier its group is made of, in the order of its group") {
	const std::map<std::string, int> lowest = { { "Runes", 4 }, { "Uniques and sets", 3 },
		{ "Bases", 1 } };
	REQUIRE(TestItems::Presets().size() == lowest.size());
	for (const TestItems::Group& group : TestItems::Presets()) {
		REQUIRE(lowest.count(group.name));
		const bool runes = group.name == "Runes";
		int before = 1;
		std::string above = "r34";
		for (const ItemForge::TestItem& preset : group.items) {
			INFO(preset.name << ": " << preset.item);
			int tier = TierOf(preset.item);
			CHECK(tier >= 1);
			CHECK(tier <= lowest.at(group.name));
			if (runes)
				CHECK(preset.item < above);
			else
				CHECK(tier >= before);
			before = tier;
			above = preset.item;

			// It is written as it would be written back, so that one added to the
			// player's own starts from the same words.
			ConditionRows::Rows rows = ConditionRows::Read(preset.item);
			CHECK(rows.more.empty());
			ItemSample::Sample sample(rows, LookUp);
			bool plain = sample.Facts().quality == ITEM_QUALITY_NORMAL;
			CHECK(sample.Facts().identified == plain);
		}
	}
}

TEST_CASE("Nothing the shipped filter ranks as high on the ground is left out") {
	// Each preset by its base and quality.
	std::set<std::string> held;
	for (const TestItems::Group& group : TestItems::Presets()) {
		for (const ItemForge::TestItem& preset : group.items) {
			ItemSample::Sample sample(ConditionRows::Read(preset.item), LookUp);
			held.insert(std::string(sample.Facts().code, 3) + " " +
				std::to_string(sample.Facts().quality));
		}
	}

	struct Ranked {
		const char* quality;
		int lowest;			// the lowest tier asked for
	};
	const Ranked qualities[] = { { "UNI", 3 }, { "SET", 3 }, { "RARE", 1 }, { "MAG", 1 },
		{ "NMAG", 1 } };
	const std::string variants[] = { "", " ETH", " SOCK=4", " ETH SOCK=4", " ILVL=99",
		" ETH ILVL=99" };
	for (const std::pair<const std::string, ItemAttributes>& base : Bases()) {
		const bool rune = IsRune(const_cast<ItemAttributes*>(&base.second));
		for (const Ranked& ranked : qualities) {
			const bool plain = std::string(ranked.quality) == "NMAG";
			if (rune && !plain)
				continue;
			for (const std::string& variant : variants) {
				std::string item = base.first + " " + ranked.quality + variant +
					(plain ? "" : " !ID");
				int tier = TierOf(item);
				if (tier == 0 || tier > (rune ? 4 : ranked.lowest))
					continue;
				INFO(item << " is tier " << tier);
				ItemSample::Sample sample(ConditionRows::Read(item), LookUp);
				CHECK(held.count(base.first + " " + std::to_string(sample.Facts().quality)));
			}
		}
	}
}

TEST_CASE("A test item is kept by its name and what it is") {
	std::vector<ItemForge::TestItem> items = { { "My amulet", "amu UNI !ID ILVL=60" },
		{ "", "r30" } };
	std::string text = ItemForge::TestItemsToJson(items);
	std::vector<ItemForge::TestItem> read;
	REQUIRE(ItemForge::TestItemsFromJson(text, read));
	CHECK(read == items);

	CHECK_FALSE(ItemForge::TestItemsFromJson("{}", read));
	CHECK(read.empty());
}
