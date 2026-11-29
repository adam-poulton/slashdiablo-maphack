#include "doctest.h"
#include <fstream>
#include <map>
#include <string>
#include "ConditionRows.h"
#include "ConditionTree.h"
#include "ItemFilter.h"
#include "ItemForge.h"
#include "ItemSample.h"
#include "ItemTables.h"

/*
 * A condition as the rows of a form, and the item a rule is previewed on, which
 * is made up from those rows.
 */

using namespace ConditionRows;

namespace {

Rows RowsOf(const std::string& items, unsigned int quality, unsigned int ethereal) {
	Rows rows;
	rows.items = items;
	rows.quality = quality;
	rows.ethereal = ethereal;
	return rows;
}

ItemFilterSettings Settings() {
	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	return settings;
}

// The tables' entry for a Thresher and for a Ber rune, and nothing else.
ItemAttributes* LookUp(const std::string& code) {
	static ItemAttributes thresher, ber;
	if (thresher.name.empty()) {
		thresher.name = "Thresher";
		thresher.flags = ITEM_GROUP_ELITE | ITEM_GROUP_POLEARM | ITEM_GROUP_ALLWEAPON;
		thresher.qualityLevel = 53;
		ber.name = "Ber Rune";
		ber.flags2 = ITEM_GROUP_RUNE;
	}
	if (code == "7s8")
		return &thresher;
	if (code == "r30")
		return &ber;
	return NULL;
}

}  // namespace

TEST_CASE("No condition fills no row") {
	CHECK(Read("") == Rows());
	CHECK(Write(Rows()) == "");
}

TEST_CASE("Each row takes what it can hold") {
	Rows rows = Read("(7s8 OR 7pa) NMAG ETH SOCK=4 ILVL>84");
	CHECK(rows.items == "7s8 7pa");
	CHECK(rows.quality == NonMagic);
	CHECK(rows.ethereal == IsEthereal);
	CHECK(rows.minSockets == 4);
	CHECK(rows.maxSockets == 4);
	CHECK(rows.minLevel == 85);
	CHECK(rows.maxLevel == NoBound);
	CHECK(rows.more.empty());

	rows = Read("UNI rin !ETH");
	CHECK(rows.items == "rin");
	CHECK(rows.quality == Unique);
	CHECK(rows.ethereal == NotEthereal);

	rows = Read("ARMOR SOCK>1 SOCK<4");
	CHECK(rows.items == "ARMOR");
	CHECK(rows.minSockets == 2);
	CHECK(rows.maxSockets == 3);
}

TEST_CASE("What no row can hold is left as it was written") {
	Rows rows = Read("!CLASSIC MAG cm3 ILVL>90 (LIFE>40 OR FHR>11)");
	CHECK(rows.quality == Magic);
	CHECK(rows.items == "cm3");
	CHECK(rows.minLevel == 91);
	CHECK(rows.more == "!CLASSIC (LIFE>40 OR FHR>11)");

	// A row is filled once. The second thing it could have held is left.
	rows = Read("UNI SET rin amu SOCK>1 SOCK>2");
	CHECK(rows.quality == Unique);
	CHECK(rows.items == "rin");
	CHECK(rows.minSockets == 2);
	CHECK(rows.more == "SET amu SOCK>2");

	// Asked at the top or not at all: a quality inside brackets is not the
	// item's quality.
	rows = Read("(UNI OR SET) rin");
	CHECK(rows.quality == AnyQuality);
	CHECK(rows.more == "UNI OR SET");
}

TEST_CASE("A condition that cannot be read is all left as text") {
	Rows rows = Read("UNI (rin");
	CHECK(rows.quality == AnyQuality);
	CHECK(rows.more == "UNI (rin");
	CHECK(Write(rows) == "UNI (rin");
}

TEST_CASE("The rows are written as a condition that fills them again") {
	Rows rows = RowsOf("7s8 7pa", NonMagic, IsEthereal);
	rows.minSockets = rows.maxSockets = 4;
	rows.minLevel = 85;
	rows.more = "!CLASSIC";
	CHECK(Write(rows) == "(7s8 OR 7pa) NMAG ETH SOCK=4 ILVL>84 !CLASSIC");
	CHECK(Read(Write(rows)) == rows);

	rows = RowsOf("rin", Unique, NotEthereal);
	rows.maxSockets = 2;
	CHECK(Write(rows) == "rin UNI !ETH SOCK<3");
	CHECK(Read(Write(rows)) == rows);

	// No sockets at all is a bound of its own.
	rows = Rows();
	rows.minSockets = rows.maxSockets = 0;
	CHECK(Write(rows) == "SOCK=0");
	CHECK(Read("SOCK=0") == rows);
}

TEST_CASE("What else is asked is asked as well, not instead") {
	Rows rows = RowsOf("", Unique, EitherWay);
	rows.more = "LIFE>40 OR FHR>11";
	// Unbracketed, the filter would read this as unique with life, or else
	// anything with recovery.
	CHECK(Write(rows) == "UNI (LIFE>40 OR FHR>11)");

	rows.quality = AnyQuality;
	CHECK(Write(rows) == "LIFE>40 OR FHR>11");
}

TEST_CASE("An item word is a code or one of the filter's words for a kind") {
	CHECK(IsItemWord("rin"));
	CHECK(IsItemWord("7s8"));
	CHECK(IsItemWord("ARMOR"));
	CHECK(IsItemWord("EQ3"));
	CHECK(IsItemWord("WP10"));
	CHECK_FALSE(IsItemWord("UNI"));
	CHECK_FALSE(IsItemWord("ETH"));
	CHECK_FALSE(IsItemWord("SOCK>2"));
	CHECK_FALSE(IsItemWord("EQ"));
}

TEST_CASE("Every shipped condition goes into rows and comes back readable") {
	std::ifstream file("Packaging/BH.cfg");
	REQUIRE(file.is_open());

	const std::string opens = "ItemDisplay[";
	unsigned int read = 0;
	std::string line;
	while (std::getline(file, line)) {
		if (line.compare(0, opens.length(), opens) != 0)
			continue;
		size_t closes = line.find("]:");
		if (closes == std::string::npos)
			continue;
		std::string condition = line.substr(opens.length(), closes - opens.length());

		Rows rows = Read(condition);
		std::string written = Write(rows);
		INFO("condition: " << condition << " written: " << written);

		ConditionTree::Node before, after;
		REQUIRE(ConditionTree::Parse(condition, before));
		REQUIRE(ConditionTree::Parse(written, after));
		// Nothing asked is lost or made up, bar two bounds on one thing that
		// meet, which are written as the one number they leave.
		if (rows.minSockets != rows.maxSockets && rows.minLevel != rows.maxLevel)
			CHECK(ConditionTree::Leaves(after).size() == ConditionTree::Leaves(before).size());
		CHECK(Read(written) == rows);
		read++;
	}
	CHECK(read > 3000);
}

TEST_CASE("A sample is the first item the rows name, as they ask for it") {
	Rows rows = RowsOf("POLEARM 7s8", NonMagic, IsEthereal);
	rows.minSockets = 4;
	rows.maxLevel = 60;

	ItemSample::Sample sample(rows, LookUp);
	REQUIRE(sample.Known());
	CHECK(sample.Name() == "Thresher");
	CHECK(sample.Facts().ethereal);
	CHECK(sample.Facts().quality == ITEM_QUALITY_NORMAL);
	CHECK(sample.Facts().level == 60);
	CHECK(sample.Facts().stats->Stat(STAT_SOCKETS, 0) == 4);

	std::map<std::string, std::string> values = sample.Values();
	CHECK(values["NAME"] == "Thresher");
	CHECK(values["CODE"] == "7s8");
	CHECK(values["SOCKETS"] == "4");
	CHECK(values["ILVL"] == "60");
}

TEST_CASE("A sample of nothing the tables hold is an item of no kind") {
	ItemSample::Sample sample(RowsOf("ARMOR zzz", Unique, EitherWay), LookUp);
	CHECK_FALSE(sample.Known());
	CHECK(sample.Name() == "Item");
	CHECK(sample.Facts().quality == ITEM_QUALITY_UNIQUE);
	CHECK(sample.Facts().level == ItemSample::DefaultLevel);
	CHECK(sample.Values()["SOCKETS"] == "0");
}

TEST_CASE("A label is filled in with what its tokens stand for") {
	std::map<std::string, std::string> values;
	values["NAME"] = "Thresher";
	values["SOCKETS"] = "4";
	CHECK(ItemSample::Fill("%ORANGE%T1 %NAME% (%SOCKETS%) %UNHEARDOF%", values) ==
		"\377c8T1 Thresher (4) %UNHEARDOF%");
}

TEST_CASE("A rule is shown on its sample whatever it would have matched") {
	ItemForge::Filter filter = ItemForge::Defaults();
	ItemForge::Rule rule;
	rule.condition = "rin UNI";		// which a Thresher is not
	rule.tier = "T1";
	rule.sets = 0;
	rule.description = "%WHITE%Make an Infinity";

	Rows rows = RowsOf("7s8", NonMagic, IsEthereal);
	rows.minSockets = rows.maxSockets = 4;
	ItemSample::Sample sample(rows, LookUp);
	ItemSample::Shown shown = ItemSample::Show(filter, rule, sample, Settings());

	// The tier's tag, then the base layer every name gets: ethereal, the white
	// of a plain item, and its sockets.
	CHECK(shown.label == "\377c8T1 \377c:Eth \377c0Thresher \377c1(4)\377c0");
	CHECK(shown.description == "\377c0Make an Infinity");
	CHECK(shown.look.pingLevel == 0);
	CHECK(shown.look.marker.fillColor == 0x60);
}

TEST_CASE("A rune is shown by its number and its name") {
	ItemForge::Filter filter;
	ItemForge::Rule rule;
	rule.look.label = "%RUNENAME% (%RUNENUM%)";

	ItemSample::Sample sample(RowsOf("r30", AnyQuality, EitherWay), LookUp);
	CHECK(ItemSample::Show(filter, rule, sample, Settings()).label == "Ber (30)");
}
