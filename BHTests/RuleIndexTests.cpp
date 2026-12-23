#include "doctest.h"
#include <map>
#include <memory>
#include <string>
#include <vector>
#include "../BH/Constants.h"
#include "../BH/ItemTables.h"
#include "FilterContext.h"
#include "ItemFacts.h"
#include "ItemFilter.h"
#include "RuleFixture.h"
#include "RuleIndex.h"

/*
 * Which rules an item is put to.
 *
 * Leaving one out that could have matched would change what the filter decides,
 * so most of what is checked here is that a rule stays where it is in doubt. That
 * the shipped filter comes out the same on recorded drops is checked with them.
 */

namespace {

// A handful of bases, enough to tell apart what the conditions read.
class Bases {
public:
	Bases() {
		Add("amu", 0, 0, 1);
		Add("rin", 0, 0, 1);
		Add("cap", ITEM_GROUP_HELM | ITEM_GROUP_NORMAL, 0, 1);
		Add("uap", ITEM_GROUP_HELM | ITEM_GROUP_ELITE, 0, 59);
		Add("gpr", 0, ITEM_GROUP_PERFECT | ITEM_GROUP_RUBY, 18);
		Add("r07", 0, ITEM_GROUP_RUNE, 17);
		Add("gld", 0, 0, 1);
	}

	const std::map<std::string, ItemAttributes*>& Rows() const { return rows; }
	std::shared_ptr<const ItemBases> Known() const {
		return std::make_shared<ItemBases>(rows);
	}

	ItemFacts ItemOf(const std::string& code) {
		ItemFacts facts = {};
		std::copy(code.begin(), code.end(), facts.code);
		facts.attrs = &held.at(code);
		return facts;
	}

private:
	void Add(const std::string& code, unsigned int flags, unsigned int flags2,
			unsigned char qualityLevel) {
		ItemAttributes& row = held[code];
		row = ItemAttributes();
		row.flags = flags;
		row.flags2 = flags2;
		row.qualityLevel = qualityLevel;
		rows[code] = &row;
	}

	std::map<std::string, ItemAttributes> held;
	std::map<std::string, ItemAttributes*> rows;
};

// The bases a rule with this condition is put to items of, in the order of their
// codes.
std::string PutTo(const std::string& condition) {
	Bases bases;
	RuleList list;
	list.Add(condition, "%NAME% kept");
	RuleIndex index(bases.Known());
	index.File(list.Rules()[0]);

	std::string codes;
	for (const std::pair<const std::string, ItemAttributes*>& row : bases.Rows())
		if (!index.For(bases.ItemOf(row.first)).name.empty())
			codes += (codes.empty() ? "" : " ") + row.first;
	return codes;
}

const std::string Every = "amu cap gld gpr r07 rin uap";

}  // namespace

TEST_CASE("A rule that names its items is put to no others") {
	CHECK(PutTo("amu") == "amu");
	CHECK(PutTo("amu OR rin") == "amu rin");
	CHECK(PutTo("HELM") == "cap uap");
	CHECK(PutTo("HELM ELT") == "uap");
	CHECK(PutTo("QLVL>50") == "uap");
	CHECK(PutTo("GEM=5") == "gpr");
	CHECK(PutTo("GEMTYPE=4") == "gpr");
	CHECK(PutTo("GEMTYPE=3") == "");
	CHECK(PutTo("RUNE>6") == "r07");
	CHECK(PutTo("amu rin") == "");
}

TEST_CASE("What an item's base does not settle rules nothing out") {
	for (const char* condition : { "", "RARE", "ETH", "ID", "!ID", "ILVL>80", "SOCK=4",
			"FILTLVL>1", "CLVL<20", "DIFF=2", "PRICE>5000", "LVLREQ<30", "ED>100",
			"FRES+LRES>40", "ALVL>50" }) {
		INFO(condition);
		CHECK(PutTo(condition) == Every);
	}
}

TEST_CASE("The two are told apart however they are put together") {
	CHECK(PutTo("amu RARE ID") == "amu");
	CHECK(PutTo("amu OR RARE") == Every);
	CHECK(PutTo("( amu OR rin ) RARE") == "amu rin");
	CHECK(PutTo("RARE ( HELM OR ( rin ETH ) )") == "cap rin uap");
}

TEST_CASE("Ruling a thing out is not mistaken for asking for it") {
	CHECK(PutTo("!amu") == "cap gld gpr r07 rin uap");
	CHECK(PutTo("!HELM") == "amu gld gpr r07 rin");
	CHECK(PutTo("!( amu OR rin )") == "cap gld gpr r07 uap");

	// A rare amulet is not one, and a plain one is: neither base is settled.
	CHECK(PutTo("!( amu RARE )") == Every);
	// No amulet can be, whatever its quality.
	CHECK(PutTo("!( amu OR RARE )") == "cap gld gpr r07 rin uap");
}

TEST_CASE("Only gold is weighed as gold") {
	CHECK(PutTo("GOLD>500") == "gld");
	// Anything else is not a pile of over 500, and nor is a smaller pile.
	CHECK(PutTo("!GOLD>500") == Every);
}

TEST_CASE("A rule its reader could not make sense of is put to nothing, as it matches nothing") {
	Bases bases;
	RuleList list;
	list.Add("amu OR", "%NAME% kept");
	RuleIndex index(bases.Known());
	index.File(list.Rules()[0]);

	ItemFacts amulet = bases.ItemOf("amu");
	FilterContext context = {};
	CHECK_FALSE(list.Rules()[0]->Evaluate(amulet, context));
	CHECK(index.For(amulet).name.empty());
	CHECK(index.Every().name.size() == 1);
}

TEST_CASE("Rules stay in the order they were written, each list its own") {
	Bases bases;
	RuleList list;
	list.Add("rin", "%NAME% ring");
	list.Add("amu", "%RED%%MAP%%NAME%");
	list.Add("RARE", "%NAME% rare%CONTINUE%");
	list.Add("cap", "");
	list.Add("amu", "");
	list.Add("amu", "%NAME% amulet{found one}");
	RuleIndex index(bases.Known());
	for (Rule* rule : list.Rules())
		index.File(rule);

	const std::vector<Rule*>& rules = list.Rules();
	const FiledRules& amulet = index.For(bases.ItemOf("amu"));
	CHECK(amulet.name == std::vector<Rule*>({ rules[1], rules[2], rules[5] }));
	CHECK(amulet.map == std::vector<Rule*>({ rules[1] }));
	CHECK(amulet.ignore == std::vector<Rule*>({ rules[4] }));
	CHECK(amulet.doNotBlock == std::vector<Rule*>({ rules[5] }));
	CHECK(amulet.description == std::vector<Rule*>({ rules[5] }));
	CHECK(index.Every().ignore == std::vector<Rule*>({ rules[3], rules[4] }));
}

TEST_CASE("An item whose row is not the tables' own is put to every rule") {
	Bases bases;
	RuleList list;
	list.Add("rin", "%NAME% ring");
	list.Add("HELM", "%NAME% helm");
	RuleIndex index(bases.Known());
	for (Rule* rule : list.Rules())
		index.File(rule);

	// A ring made out to be a helm, as a copy of its row could have it.
	ItemFacts ring = bases.ItemOf("rin");
	ItemAttributes changed = *ring.attrs;
	changed.flags = ITEM_GROUP_HELM;
	ring.attrs = &changed;
	CHECK(&index.For(ring) == &index.Every());

	ItemFacts unknown = {};
	CHECK(&index.For(unknown) == &index.Every());
	unknown = bases.ItemOf("rin");
	unknown.code[0] = 'z';
	CHECK(&index.For(unknown) == &index.Every());
}

TEST_CASE("A rule filed after an item was looked up is put to the next one") {
	Bases bases;
	RuleList list;
	list.Add("amu", "%NAME% amulet");
	list.Add("RARE", "%NAME% rare");
	RuleIndex index(bases.Known());
	index.File(list.Rules()[0]);
	CHECK(index.For(bases.ItemOf("amu")).name.size() == 1);
	index.File(list.Rules()[1]);
	CHECK(index.For(bases.ItemOf("amu")).name == list.Rules());
}

TEST_CASE("An index made before the tables were read puts an item to every rule") {
	Bases bases;
	RuleList list;
	list.Add("rin", "%NAME% ring");
	RuleIndex index;
	index.File(list.Rules()[0]);
	CHECK(index.For(bases.ItemOf("amu")).name.size() == 1);
}
