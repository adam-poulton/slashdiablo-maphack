#include "doctest.h"
#include <string>
#include <utility>
#include <vector>
#include "ConditionRows.h"
#include "ItemNames.h"

/*
 * What the items a condition names are called where they are picked and shown.
 */

using namespace ItemNames;

namespace {

std::vector<Entry> Entries() {
	std::vector<std::pair<std::string, std::string>> items;
	items.push_back({ "7s8", "Thresher" });
	items.push_back({ "rin", "ring" });
	items.push_back({ "amu", "Amulet" });
	items.push_back({ "r30", "Ber Rune" });
	// Two the game calls alike, and one with no name at all.
	items.push_back({ "hp1", "Healing Potion" });
	items.push_back({ "hp2", "Healing Potion" });
	items.push_back({ "zzz", "" });
	return Build(items);
}

const Entry* Find(const std::vector<Entry>& entries, const std::string& word) {
	for (const Entry& entry : entries)
		if (entry.word == word)
			return &entry;
	return NULL;
}

}  // namespace

TEST_CASE("The kinds come first, then the items by name") {
	std::vector<Entry> entries = Entries();
	size_t kinds = ConditionRows::ItemKinds().size();
	REQUIRE(entries.size() == kinds + 6);
	for (size_t i = 0; i < kinds; i++)
		CHECK(entries[i].kind);
	CHECK(entries[0].name == "Any armor");

	std::vector<std::string> names;
	for (size_t i = kinds; i < entries.size(); i++) {
		CHECK_FALSE(entries[i].kind);
		names.push_back(entries[i].name);
	}
	CHECK(names == std::vector<std::string>({ "Amulet", "Ber Rune", "Healing Potion (hp1)",
		"Healing Potion (hp2)", "Ring", "Thresher" }));
	CHECK(Find(entries, "zzz") == NULL);
}

TEST_CASE("Every kind a condition can name has a name of its own") {
	for (const ConditionRows::ItemKind& kind : ConditionRows::ItemKinds()) {
		CHECK(ConditionRows::IsItemWord(kind.word));
		CHECK(std::string(kind.label) != kind.word);
	}
}

TEST_CASE("An item is found by its name or by its code, whatever the case") {
	std::vector<Entry> entries = Entries();
	const Entry* thresher = Find(entries, "7s8");
	REQUIRE(thresher != NULL);
	CHECK(thresher->search.find("thresh") != std::string::npos);
	CHECK(thresher->search.find("7s8") != std::string::npos);

	const Entry* swords = Find(entries, "SWORD");
	REQUIRE(swords != NULL);
	CHECK(swords->name == "Swords");
	CHECK(swords->search.find("swords") != std::string::npos);
}

TEST_CASE("A word is shown as what it names, or as itself") {
	std::vector<Entry> entries = Entries();
	CHECK(NameOf(entries, "7s8") == "Thresher");
	CHECK(NameOf(entries, "POLEARM") == "Polearms");
	CHECK(NameOf(entries, "rin") == "Ring");
	CHECK(NameOf(entries, "xyz") == "xyz");
}

TEST_CASE("A row of items is its words, each once") {
	CHECK(Words("7s8  rin 7s8 ARMOR") == std::vector<std::string>({ "7s8", "rin", "ARMOR" }));
	CHECK(Words("").empty());
	CHECK(Joined({ "7s8", "rin" }) == "7s8 rin");
	CHECK(Joined({}) == "");
}

TEST_CASE("A row says the names it has room for and counts the rest") {
	std::vector<Entry> entries = Entries();
	std::vector<std::string> words = { "7s8", "rin", "amu", "r30" };
	auto within = [](size_t most) {
		return [most](const std::string& said) { return said.size() <= most; };
	};
	CHECK(Summary(entries, words, within(100)) == "Thresher, Ring, Amulet, Ber Rune");
	CHECK(Summary(entries, words, within(20)) == "Thresher, Ring +2");
	CHECK(Summary(entries, words, within(12)) == "Thresher +3");
	CHECK(Summary(entries, {}, within(20)) == "");
}

TEST_CASE("A range that runs backwards is said by its row") {
	CHECK(Backwards(ConditionRows::Read("")) == "");
	CHECK(Backwards(ConditionRows::Read("SOCK>1 SOCK<5 RUNE=30")) == "");
	CHECK(Backwards(ConditionRows::Read("SOCK>3 SOCK<3")) == "Sockets 4 to 2 runs backwards");
	CHECK(Backwards(ConditionRows::Read("ILVL>89 ILVL<86")) == "Item level 90 to 85 runs backwards");
	CHECK(Backwards(ConditionRows::Read("RUNE>27 RUNE<26")) == "Rune Lo to Gul runs backwards");
	CHECK(Backwards(ConditionRows::Read("GEM>4 GEM<4")) ==
		"Gem grade Perfect to Normal runs backwards");
	CHECK(Backwards(ConditionRows::Read("CLVL>79 CLVL<20")) == "Char level 80 to 19 runs backwards");
	// The first of several, in the order the form shows them.
	CHECK(Backwards(ConditionRows::Read("FILTLVL>3 FILTLVL<2 SOCK>3 SOCK<3")) ==
		"Sockets 4 to 2 runs backwards");
}

TEST_CASE("A condition is said in a few words, its items by name") {
	std::vector<Entry> entries = Entries();
	CHECK(Describe(entries, ConditionRows::Read(""), 40) == "Every item");
	CHECK(Describe(entries, ConditionRows::Read("7s8"), 40) == "Thresher");
	CHECK(Describe(entries, ConditionRows::Read("UNI (7s8 OR rin) ETH SOCK=4"), 40) ==
		"Unique Thresher, Ring, ethereal, 4 sockets");
	CHECK(Describe(entries, ConditionRows::Read("RARE"), 40) == "Rare items");
	CHECK(Describe(entries, ConditionRows::Read("POLEARM !ETH SOCK>1 SOCK<5 ILVL>84"), 40) ==
		"Polearms, not ethereal, 2-4 sockets, level 85+");
	CHECK(Describe(entries, ConditionRows::Read("SOCK=0 ILVL<10"), 40) ==
		"No sockets, level up to 9");
	CHECK(Describe(entries, ConditionRows::Read("amu !CLASSIC FILTLVL<2"), 40) ==
		"Amulet, expansion, filter level up to 1");
	CHECK(Describe(entries, ConditionRows::Read("RUNE>28"), 40) == "Rune Sur+");
	CHECK(Describe(entries, ConditionRows::Read("RUNE>25 RUNE<29"), 40) == "Rune Vex to Lo");
	CHECK(Describe(entries, ConditionRows::Read("GEM=5 GEMTYPE=4"), 40) ==
		"Gem grade Perfect, Ruby");
	CHECK(Describe(entries, ConditionRows::Read("GEM<3"), 40) == "Gem grade up to Flawed");
	CHECK(Describe(entries, ConditionRows::Read("MAG ID !rin ELT !SUP FCR=20 (LIFE>40 OR RES>19)"), 40) ==
		"Magic items, not Ring, elite, not superior, identified, Faster cast rate 20, "
		"Life 41+ or All resistances 20+");
	// What the rows cannot hold is said as it is written.
	CHECK(Describe(entries, ConditionRows::Read("amu FOOLS"), 40) == "Amulet, Fool's mod");
	CHECK(Describe(entries, ConditionRows::Read("amu !FOOLS ASSASSIN"), 40) ==
		"Amulet, no Fool's mod, playing Assassin");
	CHECK(Describe(entries, ConditionRows::Read("!DRUID"), 40) == "Not playing Druid");
	CHECK(Describe(entries, ConditionRows::Read("amu SET12"), 40) == "Amulet, SET12");
	// A long row of items ends in a count.
	CHECK(Describe(entries, ConditionRows::Read("MAG (7s8 OR rin OR amu OR r30)"), 17) ==
		"Magic Thresher, Ring +2");
}
