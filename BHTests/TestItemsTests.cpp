#include "doctest.h"
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "../BH/Constants.h"
#include "../BH/ItemTables.h"
#include "CaptureFormat.h"
#include "ConditionRows.h"
#include "ItemFilter.h"
#include "ItemForgeCodec.h"
#include "ItemSample.h"
#include "RuleFixture.h"
#include "TestItems.h"

/*
 * The items the Forge tries a filter on, put to the filter BH ships with.
 */

namespace {

// A base the fixture has no record of, and one it has that is of the same kind
// and grade.
struct Alike {
	const char* code;
	const char* name;
	const char* like;
};

const Alike Unrecorded[] = {
	{ "obf", "Dimensional Shard", "obd" },
	{ "nef", "Bloodlord Skull", "neb" },
	{ "7wa", "Berserker Axe", "7la" },
	{ "urn", "Corona", "uhm" },
	{ "uth", "Lacquered Plate", "uar" },
	{ "7fl", "Scourge", "7mt" },
	{ "ush", "Troll Nest", "uit" },
	{ "6lw", "Hydra Bow", "6s7" },
	{ "6ws", "Archon Staff", "6cs" },
	{ "9ws", "Divine Scepter", "wsp" },
};

// What the game's tables say of each base.
std::map<std::string, ItemAttributes>& Bases() {
	static std::map<std::string, ItemAttributes> bases;
	if (!bases.empty())
		return bases;

	std::ifstream file("BHTests/fixtures/tables.txt");
	REQUIRE(file.is_open());
	std::string line;
	while (std::getline(file, line)) {
		if (!line.empty() && line[line.length() - 1] == '\r')
			line.erase(line.length() - 1);
		CaptureFormat::Fields r = CaptureFormat::ParseLine(line);
		if (r.type != "itemattrs")
			continue;
		ItemAttributes item = {};
		std::string code = r.Text("code");
		item.name = r.Text("name");
		item.category = r.Text("category");
		for (size_t c = 0; c < code.length() && c < 4; c++)
			item.code[c] = code[c];
		item.flags = (unsigned int)r.Number("flags");
		item.flags2 = (unsigned int)r.Number("flags2");
		item.qualityLevel = (unsigned char)r.Number("qualityLevel");
		item.magicLevel = (unsigned char)r.Number("magicLevel");
		bases[code] = item;
	}
	for (const Alike& each : Unrecorded) {
		if (bases.count(each.code))
			continue;
		REQUIRE(bases.count(each.like));
		bases[each.code] = bases[each.like];
		bases[each.code].name = each.name;
	}
	for (int rune = 1; rune <= 33; rune++) {
		std::string code = (rune < 10 ? "r0" : "r") + std::to_string(rune);
		if (!bases.count(code)) {
			bases[code] = bases["r31"];
			bases[code].name = code;
		}
	}
	return bases;
}

ItemAttributes* LookUp(const std::string& code) {
	std::map<std::string, ItemAttributes>::iterator found = Bases().find(code);
	return found == Bases().end() ? NULL : &found->second;
}

// The lines of the shipped filter that name an item.
const std::vector<Rule*>& ShippedNames() {
	static RuleList rules;
	static std::vector<Rule*> naming;
	if (!naming.empty())
		return naming;

	std::ifstream file("Packaging/BH.cfg");
	REQUIRE(file.is_open());
	const std::string opens = "ItemDisplay[";
	std::string line;
	while (std::getline(file, line)) {
		size_t closes = line.find("]:");
		if (line.compare(0, opens.length(), opens) != 0 || closes == std::string::npos)
			continue;
		std::string does = line.substr(closes + 2);
		rules.Add(line.substr(opens.length(), closes - opens.length()),
			does.substr(0, does.find("//")));
	}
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
