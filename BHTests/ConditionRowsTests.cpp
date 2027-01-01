#include "doctest.h"
#include <fstream>
#include <map>
#include <string>
#include "ConditionRows.h"
#include "ConditionStats.h"
#include "ConditionTree.h"
#include "ItemFilter.h"
#include "ItemForge.h"
#include "ItemSample.h"
#include "ItemTables.h"
#include "TableFixture.h"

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
	Rows rows = Read("MAG cm3 ILVL>90 SET12 (ETH OR REPAIR>0)");
	CHECK(rows.quality == Magic);
	CHECK(rows.items == "cm3");
	CHECK(rows.minLevel == 91);
	CHECK(rows.more == "SET12 (ETH OR REPAIR>0)");

	// A row is filled once. The second thing it could have held is left, or
	// where it is a number asked of something, is a stat row.
	rows = Read("UNI SET rin amu SOCK>1 SOCK>2");
	CHECK(rows.quality == Unique);
	CHECK(rows.items == "rin");
	CHECK(rows.minSockets == 2);
	REQUIRE(rows.stats.size() == 1);
	CHECK(rows.stats[0] == StatRow("SOCK", '>', 2));
	CHECK(rows.more == "SET amu");

	// Asked at the top or not at all: a quality inside brackets is not the
	// item's quality.
	rows = Read("(UNI OR SET) rin");
	CHECK(rows.quality == AnyQuality);
	CHECK(rows.more == "UNI OR SET");
}

TEST_CASE("What an item is or is not has a row each") {
	Rows rows = Read("!CLASSIC UNI ETH 7pa !ID !RW !SUP ELT");
	CHECK(rows.gameType == Expansion);
	CHECK(rows.identified == No);
	CHECK(rows.runeword == No);
	CHECK(rows.make == NotSuperior);
	CHECK(rows.grades == GradeElite);
	CHECK(rows.more.empty());
	CHECK(Write(rows) == "7pa UNI ELT !SUP ETH !ID !RW !CLASSIC");

	rows = Read("CLASSIC ID RW INF (NORM OR EXC)");
	CHECK(rows.gameType == Classic);
	CHECK(rows.identified == Yes);
	CHECK(rows.runeword == Yes);
	CHECK(rows.make == Inferior);
	CHECK(rows.grades == (GradeNormal | GradeExceptional));
	CHECK(Write(rows) == "(NORM OR EXC) INF ID RW CLASSIC");

	// An expansion game is said either way round.
	CHECK(Read("XP").gameType == Expansion);
	CHECK(Read("!XP").gameType == Classic);

	rows = Read("RARE WEAPON FOOLS");
	CHECK(rows.fools == Yes);
	CHECK(rows.more.empty());
	CHECK(Write(rows) == "WEAPON RARE FOOLS");
	CHECK(Read("!FOOLS").fools == No);
	CHECK(Write(Read("!FOOLS")) == "!FOOLS");
}

TEST_CASE("The character's class is a row, asked for or against") {
	const char* const words[] = { "AMAZON", "SORCERESS", "NECROMANCER", "PALADIN",
		"BARBARIAN", "DRUID", "ASSASSIN" };
	for (unsigned int i = 0; i < CharClasses; i++) {
		const std::string word = words[i];
		CAPTURE(word);
		CHECK(Read(word).charClass == i + 1);
		CHECK(Write(Read(word)) == word);
		CHECK(Read("!" + word).charClass == CharClasses + i + 1);
		CHECK(Write(Read("!" + word)) == "!" + word);
		CHECK(std::string(CharClassLabel(CharClasses + i + 1)) ==
			std::string("Not ") + CharClassLabel(i + 1));
	}

	// A second class is left as it was written.
	Rows rows = Read("SIN !ASSASSIN !DRUID CLVL>80 !CLASSIC");
	CHECK(rows.items == "SIN");
	CHECK(rows.charClass == 2 * CharClasses);
	CHECK(rows.more == "!DRUID");
	CHECK(Write(rows) == "SIN !CLASSIC !ASSASSIN CLVL>80 !DRUID");
}

TEST_CASE("Items it must not be are kept apart from items it must be") {
	Rows rows = Read("HELM !urn !uhm !xhm MAG");
	CHECK(rows.items == "HELM");
	CHECK(rows.notItems == "urn uhm xhm");
	CHECK(rows.more.empty());
	CHECK(Write(rows) == "HELM !urn !uhm !xhm MAG");
	CHECK(Read(Write(rows)) == rows);
}

TEST_CASE("The game and the things only some items have are rows of their own") {
	Rows rows = Read("GEM>3 GEMTYPE=4 FILTLVL<2 CLVL<20 DIFF=2");
	CHECK(rows.minGem == 4);
	CHECK(rows.gemType == 4);
	CHECK(rows.maxFilter == 1);
	CHECK(rows.maxChar == 19);
	CHECK(rows.difficulty == 3);
	CHECK(rows.stats.empty());
	CHECK(rows.more.empty());
	CHECK(Write(rows) == "GEM>3 GEMTYPE=4 FILTLVL<2 CLVL<20 DIFF=2");

	rows = Read("RUNE>25 RUNE<29");
	CHECK(rows.minRune == 26);
	CHECK(rows.maxRune == 28);
	CHECK(Write(rows) == "RUNE>25 RUNE<29");
}

TEST_CASE("A rune or a gem grade there is no such one of is a stat row") {
	// Ends that are a rune and a gem grade: El to Zod, chipped to perfect.
	Rows rows = Read("RUNE>0 RUNE<34 GEM>0 GEM<6");
	CHECK(rows.minRune == 1);
	CHECK(rows.maxRune == (int)Runes);
	CHECK(rows.minGem == 1);
	CHECK(rows.maxGem == (int)GemGrades);
	CHECK(rows.stats.empty());

	rows = Read("RUNE>33 GEM=0 GEM<7");
	CHECK(rows.minRune == NoBound);
	CHECK(rows.minGem == NoBound);
	CHECK(rows.maxGem == NoBound);
	REQUIRE(rows.stats.size() == 3);
	CHECK(rows.stats[0] == StatRow("RUNE", '>', 33));
	CHECK(rows.stats[1] == StatRow("GEM", '=', 0));
	CHECK(rows.stats[2] == StatRow("GEM", '<', 7));
	CHECK(Read(Write(rows)) == rows);
}

TEST_CASE("A range runs backwards only with both ends, the lower past the upper") {
	CHECK(Backwards(4, 2));
	CHECK_FALSE(Backwards(2, 4));
	CHECK_FALSE(Backwards(3, 3));
	CHECK_FALSE(Backwards(4, NoBound));
	CHECK_FALSE(Backwards(NoBound, 2));
}

TEST_CASE("A range of runes is kept from running backwards") {
	// The end that was not moved follows the one that was.
	unsigned int min = 28, max = 26;
	KeepInOrder(min, max, true);
	CHECK(min == 28);
	CHECK(max == 28);
	min = 28, max = 26;
	KeepInOrder(min, max, false);
	CHECK(min == 26);
	CHECK(max == 26);

	// A range in order, or open at either end, is left as it is.
	min = 26, max = 28;
	KeepInOrder(min, max, true);
	CHECK(min == 26);
	CHECK(max == 28);
	min = 30, max = 0;
	KeepInOrder(min, max, true);
	CHECK(max == 0);
	min = 0, max = 2;
	KeepInOrder(min, max, false);
	CHECK(min == 0);
}

TEST_CASE("Runes and gem grades are offered by name, in the order they count") {
	CHECK(std::string(RuneLabel(0)) == "Any");
	CHECK(std::string(RuneLabel(1)) == "El");
	CHECK(std::string(RuneLabel(30)) == "Ber");
	CHECK(std::string(RuneLabel(Runes)) == "Zod");
	CHECK(std::string(RuneLabel(Runes + 1)).empty());
	CHECK(std::string(GemGradeLabel(0)) == "Any");
	CHECK(std::string(GemGradeLabel(1)) == "Chipped");
	CHECK(std::string(GemGradeLabel(GemGrades)) == "Perfect");
	CHECK(std::string(GemGradeLabel(GemGrades + 1)).empty());
}

TEST_CASE("A number asked of anything else is a stat row") {
	Rows rows = Read("MAG TABSK48>2 SK271>2 FCR=20 LRES+FRES>14 STAT144=20 MULTI107,36>2");
	REQUIRE(rows.stats.size() == 6);
	CHECK(rows.stats[0] == StatRow("TABSK48", '>', 2));
	CHECK(rows.stats[2] == StatRow("FCR", '=', 20));
	CHECK(rows.stats[3] == StatRow("LRES+FRES", '>', 14));
	CHECK(rows.stats[5] == StatRow("MULTI107,36", '>', 2));
	CHECK(rows.more.empty());
	CHECK(Write(rows) == "MAG TABSK48>2 SK271>2 FCR=20 LRES+FRES>14 STAT144=20 MULTI107,36>2");

	// What is not a number asked of one thing is not one.
	StatRow asked;
	CHECK_FALSE(IsComparison("UNI", asked));
	CHECK_FALSE(IsComparison("rin", asked));
	CHECK_FALSE(IsComparison("FCR>", asked));
	CHECK_FALSE(IsComparison("FCR>x", asked));
	CHECK_FALSE(IsComparison("COUNT>1,FRES>30,LRES>30", asked));
	CHECK(Read("COUNT>1,FRES>30,LRES>30").more == "COUNT>1,FRES>30,LRES>30");
}

TEST_CASE("Stats any of which will do are rows joined by or") {
	Rows rows = Read("RARE FCR=20 (STR+DEX>14 OR LIFE>28) (RES>14 OR (FRES+LRES>24))");
	REQUIRE(rows.stats.size() == 5);
	CHECK(rows.stats[0] == StatRow("FCR", '=', 20));
	CHECK(rows.stats[1] == StatRow("STR+DEX", '>', 14));
	CHECK(rows.stats[2] == StatRow("LIFE", '>', 28, true));
	CHECK(rows.stats[3] == StatRow("RES", '>', 14));
	CHECK(rows.stats[4] == StatRow("FRES+LRES", '>', 24, true));
	CHECK(rows.more.empty());
	CHECK(Write(rows) == "RARE FCR=20 (STR+DEX>14 OR LIFE>28) (RES>14 OR FRES+LRES>24)");
	CHECK(Read(Write(rows)) == rows);

	// Even of something with a row of its own, which a row cannot say.
	rows = Read("(SOCK=0 OR SOCK=4)");
	CHECK(rows.minSockets == NoBound);
	REQUIRE(rows.stats.size() == 2);
	CHECK(rows.stats[1] == StatRow("SOCK", '=', 4, true));

	// One that holds anything else is left as it was written.
	CHECK(Read("(RES>14 OR ETH)").more == "RES>14 OR ETH");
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
	rows.more = "SET12";
	CHECK(Write(rows) == "(7s8 OR 7pa) NMAG ETH SOCK=4 ILVL>84 SET12");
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
	rows.more = "FOOLS OR ETH";
	// Unbracketed, the filter would read this as a unique fool's item, or else
	// anything ethereal.
	CHECK(Write(rows) == "UNI (FOOLS OR ETH)");

	rows.quality = AnyQuality;
	CHECK(Write(rows) == "FOOLS OR ETH");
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
	unsigned int read = 0, whole = 0;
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
		// Nothing asked is lost or made up. Two bounds on one thing that meet are
		// written as the one number they leave, so there can be fewer leaves, and
		// never more.
		CHECK(ConditionTree::Leaves(after).size() <= ConditionTree::Leaves(before).size());
		CHECK(Read(written) == rows);
		read++;
		if (rows.more.empty())
			whole++;
	}
	CHECK(read > 3000);
	// Nearly every shipped rule is said by the rows alone, with nothing left to
	// write out by hand.
	CHECK(whole * 100 >= read * 98);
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

TEST_CASE("A sample is named as the game names its base, not as its table row does") {
	TableFixture::Load();
	static ItemAttributes amulet, charm;
	amulet.name = "amulet";
	charm.name = "Charm Small";
	ItemSample::Lookup misc = [](const std::string& code) -> ItemAttributes* {
		return code == "amu" ? &amulet : code == "cm1" ? &charm : NULL;
	};

	ItemSample::Sample sample(Read("amu"), misc);
	CHECK(sample.Name() == "Amulet");
	CHECK(sample.Values()["NAME"] == "Amulet");
	CHECK(ItemSample::Sample(Read("cm1"), misc).Name() == "Small Charm");
}

TEST_CASE("A sample of nothing the tables hold is an item of no kind") {
	ItemSample::Sample sample(RowsOf("ARMOR zzz", Unique, EitherWay), LookUp);
	CHECK_FALSE(sample.Known());
	CHECK(sample.Name() == "Item");
	CHECK(sample.Facts().quality == ITEM_QUALITY_UNIQUE);
	CHECK(sample.Facts().level == ItemSample::DefaultLevel);
	CHECK(sample.Values()["SOCKETS"] == "0");
}

TEST_CASE("A sample is as it drops where the rows do not say") {
	ItemSample::Sample unique(Read("7s8 UNI"), LookUp);
	CHECK_FALSE(unique.Facts().identified);
	CHECK(ItemSample::Sample(Read("7s8 UNI ID"), LookUp).Facts().identified);
	CHECK(ItemSample::Sample(Read("7s8 NMAG"), LookUp).Facts().identified);
	CHECK(ItemSample::Sample(Read("7s8 NMAG SUP"), LookUp).Facts().quality ==
		ITEM_QUALITY_SUPERIOR);
}

TEST_CASE("A sample has the stats the rows ask for") {
	ItemSample::Sample sample(Read("7s8 SK117>2 FCR=20 LIFE>39 ED<10"), LookUp);
	CHECK(sample.Facts().stats->Stat(STAT_SINGLESKILL, 117) == 3);
	CHECK(sample.Facts().stats->Stat(STAT_FASTERCAST, 0) == 20);
	CHECK(sample.Facts().stats->Stat(STAT_MAXHP, 0) > 39 * 256);
}

TEST_CASE("A sample has every stat behind a word that stands for several") {
	static ItemAttributes armor;
	armor.name = "Armor";
	armor.flags = ITEM_GROUP_ALLARMOR;
	ItemSample::Lookup worn = [](const std::string&) { return &armor; };
	ItemSample::Sample helm(Read("uap RES=30 ED>99 MAXDUR=15"), worn);
	const StatSource& has = *helm.Facts().stats;
	CHECK(has.Stat(STAT_FIRERESIST, 0) == 30);
	CHECK(has.Stat(STAT_COLDRESIST, 0) == 30);
	CHECK(has.Stat(STAT_LIGHTNINGRESIST, 0) == 30);
	CHECK(has.Stat(STAT_POISONRESIST, 0) == 30);
	CHECK(has.Stat(STAT_ENHANCEDDEFENSE, 0) == 100);
	CHECK(has.Stat(STAT_ENHANCEDMAXIMUMDAMAGE, 0) == 0);
	CHECK(has.Stat(STAT_ENHANCEDMAXDURABILITY, 0) == 15);

	ItemSample::Sample thresher(Read("7s8 ED=200"), LookUp);
	CHECK(thresher.Facts().stats->Stat(STAT_ENHANCEDMAXIMUMDAMAGE, 0) == 200);
	CHECK(thresher.Facts().stats->Stat(STAT_ENHANCEDMINIMUMDAMAGE, 0) == 200);
	CHECK(thresher.Facts().stats->Stat(STAT_ENHANCEDDEFENSE, 0) == 0);
}

TEST_CASE("A sample can be named by a rune's number or a gem's grade and type") {
	CHECK(ItemSample::Sample(Read("RUNE=30"), LookUp).Name() == "Ber Rune");
	std::string asked;
	ItemSample::Lookup noting = [&asked](const std::string& code) -> ItemAttributes* {
		asked = code;
		return NULL;
	};
	ItemSample::Sample topaz(Read("GEM=5 GEMTYPE=6"), noting);
	CHECK(asked == "gpy");
	ItemSample::Sample skull(Read("GEM=4 GEMTYPE=7"), noting);
	CHECK(asked == "skl");
}

TEST_CASE("A sample is judged in the game the rows ask for, or else the expansion") {
	FilterContext context = ItemSample::Sample(Read("7s8"), LookUp).Context();
	CHECK(context.charFlags == PLAYER_TYPE_EXPANSION);
	CHECK(context.difficulty == 2);
	ItemSample::Sample classic(Read("7s8 CLASSIC DIFF=0 CLVL<15"), LookUp);
	context = classic.Context();
	CHECK(context.charFlags == 0);
	CHECK(context.difficulty == 0);
	CHECK(context.charStats->Stat(STAT_LEVEL, 0) == 14);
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

TEST_CASE("A sample's name is in the colour the game writes it in on the ground") {
	auto color = [](unsigned int quality, unsigned int ethereal, int sockets) {
		Rows rows = RowsOf("7s8", quality, ethereal);
		if (sockets > 0)
			rows.minSockets = rows.maxSockets = sockets;
		ItemSample::Sample sample(rows, LookUp);
		return ItemSample::Show(ItemForge::Filter(), ItemForge::Rule(), sample, Settings()).color;
	};
	CHECK(color(AnyQuality, EitherWay, 0) == White);
	CHECK(color(NonMagic, IsEthereal, 0) == Grey);
	CHECK(color(NonMagic, EitherWay, 4) == Grey);
	CHECK(color(Magic, IsEthereal, 0) == Blue);
	CHECK(color(Rare, EitherWay, 2) == Yellow);
	CHECK(color(Set, EitherWay, 0) == Green);
	CHECK(color(Unique, EitherWay, 0) == Gold);
}

TEST_CASE("A rune is shown by its number and its name") {
	ItemForge::Filter filter;
	ItemForge::Rule rule;
	rule.look.label = "%RUNENAME% (%RUNENUM%)";

	ItemSample::Sample sample(RowsOf("r30", AnyQuality, EitherWay), LookUp);
	CHECK(ItemSample::Show(filter, rule, sample, Settings()).label == "Ber (30)");
}

TEST_CASE("A stat's word is taken apart and put back together") {
	unsigned int kind = 0;
	int param = 0;
	REQUIRE(ConditionStats::Split("FCR", kind, param));
	CHECK(std::string(ConditionStats::Kinds()[kind].label) == "Faster cast rate");
	CHECK(ConditionStats::Join(kind, param) == "FCR");

	REQUIRE(ConditionStats::Split("TABSK48", kind, param));
	CHECK(ConditionStats::Kinds()[kind].param == ConditionStats::TabParam);
	CHECK(param == 48);
	CHECK(ConditionStats::Join(kind, param) == "TABSK48");

	// The longest word that fits: a character's stat is not a stat with CHAR
	// ahead of it, nor skill charges a skill.
	REQUIRE(ConditionStats::Split("CHARSTAT12", kind, param));
	CHECK(std::string(ConditionStats::Kinds()[kind].word) == "CHARSTAT");
	REQUIRE(ConditionStats::Split("CHSK236", kind, param));
	CHECK(std::string(ConditionStats::Kinds()[kind].word) == "CHSK");
	CHECK(param == 236);

	CHECK_FALSE(ConditionStats::Split("LRES+FRES", kind, param));
	CHECK_FALSE(ConditionStats::Split("SK", kind, param));
	CHECK_FALSE(ConditionStats::Split("NOTASTAT", kind, param));
}

TEST_CASE("A stat is shown by what it is called") {
	ConditionStats::Names names;
	names.skill = [](int skill) {
		return skill == 271 ? std::string("Lightning Sentry") : std::string();
	};
	names.stat = [](int stat) {
		return stat == 7 ? std::string("Life") : stat == 60 ? std::string("Life stolen per hit") :
			std::string();
	};
	names.scale = [](int stat) { return stat == 7 ? 256 : 1; };
	CHECK(ConditionStats::Label("FCR", names) == "Faster cast rate");
	CHECK(ConditionStats::Label("TABSK48", names) == "Assassin traps skills");
	CHECK(ConditionStats::Label("CLSK6", names) == "Assassin skills");
	CHECK(ConditionStats::Label("SK271", names) == "Lightning Sentry");
	CHECK(ConditionStats::Label("SK9", names) == "Skill 9");
	CHECK(ConditionStats::Label("CHSK271", names) == "Lightning Sentry charges");
	CHECK(ConditionStats::Label("LRES+FRES", names) ==
		"Lightning resistance + Fire resistance");
	CHECK(ConditionStats::Label("STAT60", names) == "Life stolen per hit");
	CHECK(ConditionStats::Label("CHARSTAT7", names) == "Life (character)");
	CHECK(ConditionStats::Label("STAT144", names) == "Stat 144");
	CHECK(ConditionStats::Label("CHARSTAT144", names) == "Character stat 144");
	CHECK(ConditionStats::Label("MULTI107,36", names) == "MULTI107,36");

	CHECK(ConditionStats::Describe(StatRow("FCR", '>', 19), names) == "Faster cast rate 20+");
	CHECK(ConditionStats::Describe(StatRow("LIFE", '=', 40), names) == "Life 40");
	CHECK(ConditionStats::Describe(StatRow("SOCK", '<', 3), names) == "Sockets under 3");
	CHECK(ConditionStats::Describe(StatRow("STAT60", '>', 4), names) == "Life stolen per hit 5+");
	// Life is held at 256 for each point, and is said in points.
	CHECK(ConditionStats::Describe(StatRow("STAT7", '>', 2559), names) == "Life 10+");
	CHECK(ConditionStats::Describe(StatRow("STAT7", '<', 2560), names) == "Life under 10");
	CHECK(ConditionStats::Describe(StatRow("STAT7", '>', 2560), names) == "STAT7>2560");
	CHECK(ConditionStats::Describe(StatRow("LIFE", '>', 9), names) == "Life 10+");
}

TEST_CASE("A number asked of a stat is held as the game holds it and shown as it shows it") {
	int shown = -1;
	for (int scale : { 1, 256 }) {
		for (char op : { '>', '=', '<' }) {
			for (int value : { 1, 20, 999999 }) {
				REQUIRE(ConditionStats::Shown(op, ConditionStats::Held(op, value, scale), scale, shown));
				CHECK(shown == value);
			}
		}
	}
	CHECK(ConditionStats::Held('>', 20, 1) == 19);
	CHECK(ConditionStats::Held('>', 10, 256) == 2559);
	// At least none is asked of everything, so it is at least one.
	CHECK(ConditionStats::Held('>', 0, 1) == 0);
	CHECK(ConditionStats::Held('>', 0, 256) == 255);
	CHECK_FALSE(ConditionStats::Shown('=', 100, 256, shown));
}

TEST_CASE("Every stat a shipped rule asks about has a name") {
	std::ifstream file("Packaging/BH.cfg");
	REQUIRE(file.is_open());
	unsigned int asked = 0, named = 0;
	std::string line;
	while (std::getline(file, line)) {
		if (line.compare(0, 12, "ItemDisplay[") != 0)
			continue;
		size_t closes = line.find("]:");
		if (closes == std::string::npos)
			continue;
		for (const StatRow& row : Read(line.substr(12, closes - 12)).stats) {
			asked++;
			if (ConditionStats::Label(row.what, ConditionStats::Names()) != row.what)
				named++;
		}
	}
	CHECK(asked > 2000);
	CHECK(named == asked);
}

TEST_CASE("A sum is taken apart into the stats it adds") {
	std::vector<std::string> parts;
	REQUIRE(ConditionStats::SplitSum("LRES+FRES+CRES", parts));
	CHECK(parts == std::vector<std::string>({ "LRES", "FRES", "CRES" }));

	CHECK_FALSE(ConditionStats::SplitSum("LRES", parts));
	CHECK_FALSE(ConditionStats::SplitSum("LRES+", parts));
	CHECK_FALSE(ConditionStats::SplitSum("LRES+FCR", parts));
	CHECK_FALSE(ConditionStats::SplitSum("", parts));
	// Every stat that can be added has a name to be picked by.
	for (const std::string& word : ConditionStats::SumWords())
		CHECK(ConditionStats::Label(word, ConditionStats::Names()) != word);
}
