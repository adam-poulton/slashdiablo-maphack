#include "doctest.h"
#include <string>
#include <vector>
#include "BaseFixture.h"
#include "ConditionRows.h"
#include "MadeItem.h"
#include "TestItems.h"

/*
 * An item described by hand, between the condition it is kept as and the fields of
 * the form it is described in.
 */

using namespace MadeItem;
using BaseFixture::LookUp;

namespace {

Fields FieldsOf(const std::string& item) {
	return Read(ConditionRows::Read(item), LookUp);
}

// An item after its fields have been changed in some way.
template <class Change> std::string Changed(const std::string& item, Change change) {
	ConditionRows::Rows rows = ConditionRows::Read(item);
	const Fields was = Read(rows, LookUp);
	Fields now = was;
	change(now);
	Write(rows, was, now);
	return ConditionRows::Write(rows);
}

ItemDescription::Base Base(const char* type, bool weapon, int defense, int sockets) {
	ItemDescription::Base base;
	base.type = type;
	base.weapon = weapon;
	base.defense = ItemDescription::Range(defense, defense);
	base.maxSockets = sockets;
	return base;
}

std::vector<std::string> Names(const std::vector<const Choice*>& found) {
	std::vector<std::string> names;
	for (const Choice* each : found)
		names.push_back(each->name);
	return names;
}

const std::vector<Choice>& Choices() {
	static const std::vector<Choice> choices = {
		Choice("Amulet", "Amulet", "amu"),
		Choice("Berserker Axe", "Elite Axe", "7wa"),
		Choice("Ber Rune", "Rune", "r30"),
		Choice("Ring Mail", "Armor", "rng"),
		Choice("Ring", "Ring", "rin"),
		Choice("Shako", "Elite Helm", "uap"),
		Choice("Griffon's Eye", "Unique Diadem", "ci3", Unique, 84),
		Choice("Harlequin Crest", "Unique Shako", "uap", Unique, 69),
		Choice("Mara's Kaleidoscope", "Unique Amulet", "amu", Unique, 80),
		Choice("Tal Rasha's Adjudication", "Set Amulet", "amu", Set, 67),
		Choice("Tyrael's Might", "Unique Sacred Armor", "uar", Unique, 87),
	};
	return choices;
}

}  // namespace

TEST_CASE("An item's fields are what the sample made of it is") {
	Fields fields = FieldsOf("ci3 UNI !ID");
	CHECK(fields.code == "ci3");
	CHECK(fields.quality == Unique);
	CHECK(fields.level == 85);
	CHECK_FALSE(fields.identified);
	CHECK_FALSE(fields.ethereal);

	fields = FieldsOf("7ws NMAG SUP SOCK=5 ETH ILVL=40");
	CHECK(fields.quality == Superior);
	CHECK(fields.sockets == 5);
	CHECK(fields.level == 40);
	CHECK(fields.ethereal);
	CHECK(fields.identified);

	CHECK(FieldsOf("").code.empty());
	CHECK(FieldsOf("RUNE=33").code == "r33");
}

TEST_CASE("An item that is only looked at is left as it is written") {
	for (const TestItems::Group& group : TestItems::Presets()) {
		for (const ItemForge::TestItem& item : group.items) {
			const ConditionRows::Rows before = ConditionRows::Read(item.item);
			ConditionRows::Rows after = before;
			const Fields fields = Read(before, LookUp);
			Write(after, fields, fields);
			CHECK_MESSAGE(after == before, item.name);
		}
	}
}

TEST_CASE("Only the field that is changed is written, and the rest is kept") {
	CHECK(FieldsOf(Changed("7ws NMAG SK117=3", [](Fields& now) { now.sockets = 4; })).sockets == 4);
	const std::string socketed =
		Changed("7ws NMAG SK117=3 CLVL>20", [](Fields& now) { now.sockets = 4; });
	CHECK(socketed.find("SK117=3") != std::string::npos);
	CHECK(socketed.find("CLVL>20") != std::string::npos);
	// What is as an item drops is not said at all.
	CHECK(Changed(socketed, [](Fields& now) { now.sockets = 0; }).find("SOCK") == std::string::npos);
	CHECK(Changed("7ws NMAG ILVL=40", [](Fields& now) { now.level = 85; }).find("ILVL") ==
		std::string::npos);
}

TEST_CASE("Every quality can be set, and is read back") {
	for (unsigned int quality = 0; quality < QualityCount; quality++) {
		const std::string made = Changed("7ws", [&](Fields& now) { now.quality = quality; });
		CHECK_MESSAGE(FieldsOf(made).quality == quality, QualityLabel(quality));
	}
}

TEST_CASE("An item that turns from plain to not is identified as such an item drops") {
	const std::string rare = Changed("7ws NMAG", [](Fields& now) { now.quality = Rare; });
	CHECK_FALSE(FieldsOf(rare).identified);
	const std::string known = Changed(rare, [](Fields& now) { now.identified = true; });
	CHECK(FieldsOf(known).identified);
	CHECK(FieldsOf(Changed(known, [](Fields& now) { now.quality = Magic; })).identified);
	CHECK(FieldsOf(Changed(rare, [](Fields& now) { now.quality = Normal; })).identified);
}

TEST_CASE("Another item picked takes the place of whatever named the last") {
	const std::string made = Changed("RUNE=33", [](Fields& now) { now.code = "7ws"; });
	CHECK(FieldsOf(made).code == "7ws");
	CHECK(made.find("RUNE") == std::string::npos);
}

TEST_CASE("An item has the stats it was made to, and nothing asked of it besides") {
	const std::vector<ConditionRows::StatRow> has = StatsOf(ConditionRows::Read(
		"7ws SK117=3 FCR>9 PRICE>1000 IAS<20 FRES+CRES>30 (LIFE>20 OR MANA>40)"));
	REQUIRE(has.size() == 3);
	CHECK(has[0] == ConditionRows::StatRow("SK117", '=', 3));
	CHECK(has[1] == ConditionRows::StatRow("FCR", '=', 10));
	CHECK(has[2] == ConditionRows::StatRow("LIFE", '=', 21));
}

TEST_CASE("An item can be no more than what it is made on") {
	ItemDescription::Base helm = Base("helm", false, 98, 2), sword = Base("swor", true, 0, 6);
	ItemDescription::Base ring = Base("ring", false, 0, 0), rune = Base("rune", false, 0, 0);
	CHECK(LimitsOf(&helm).ethereal);
	CHECK(LimitsOf(&helm).sockets == 2);
	CHECK(LimitsOf(&sword).ethereal);
	CHECK(LimitsOf(&ring).qualities);
	CHECK_FALSE(LimitsOf(&ring).ethereal);
	CHECK_FALSE(LimitsOf(&rune).qualities);
	CHECK_FALSE(LimitsOf(NULL).qualities);
	CHECK(LimitsOf(&ring).plainest == Magic);
	CHECK(LimitsOf(&helm).plainest == Inferior);
	CHECK(LimitsOf(&rune).plainest == Normal);

	Fields fields;
	fields.quality = Rare;
	fields.sockets = 4;
	fields.ethereal = true;
	CHECK(Within(fields, LimitsOf(&helm)).sockets == 2);
	CHECK(Within(fields, LimitsOf(&helm)).ethereal);
	CHECK(Within(fields, LimitsOf(&rune)) == Fields());
}

TEST_CASE("What is typed finds items by the start of their names first") {
	CHECK(Names(Find(Choices(), "ber", 9)) ==
		std::vector<std::string>({ "Ber Rune", "Berserker Axe" }));
	CHECK(Names(Find(Choices(), "eye", 9)) == std::vector<std::string>({ "Griffon's Eye" }));
	CHECK(Names(Find(Choices(), "shako", 9)) ==
		std::vector<std::string>({ "Shako", "Harlequin Crest" }));
	CHECK(Names(Find(Choices(), "amulet", 2)) ==
		std::vector<std::string>({ "Amulet", "Mara's Kaleidoscope" }));
	CHECK(Names(Find(Choices(), "ring", 9)) == std::vector<std::string>({ "Ring", "Ring Mail" }));
	CHECK(Find(Choices(), "  ", 9).empty());
	CHECK(Find(Choices(), "zzz", 9).empty());
}

TEST_CASE("Every word typed has to be found, in whatever order") {
	CHECK(Names(Find(Choices(), "amulet set", 9)) ==
		std::vector<std::string>({ "Tal Rasha's Adjudication" }));
	CHECK(Names(Find(Choices(), " Unique  sha", 9)) ==
		std::vector<std::string>({ "Harlequin Crest" }));
}

TEST_CASE("A unique picked is its base dropping as one, at a level it can") {
	const ItemDescription::Base helm = Base("circ", false, 50, 3);
	const Choice griffon = *Find(Choices(), "griffon", 1)[0];
	const Choice might = *Find(Choices(), "tyrael", 1)[0];
	Fields fields;
	fields.sockets = 2;
	fields = Picked(fields, griffon, LimitsOf(&helm));
	CHECK(fields.code == "ci3");
	CHECK(fields.quality == Unique);
	CHECK(fields.sockets == 0);
	CHECK(fields.level == 85);
	CHECK(Picked(fields, might, LimitsOf(&helm)).level == 87);
}

TEST_CASE("A base picked keeps the quality, unless that came with a unique") {
	const ItemDescription::Base axe = Base("axe", true, 0, 6), rune = Base("rune", false, 0, 0);
	const Choice berserker = *Find(Choices(), "berserker", 1)[0], ber = *Find(Choices(), "ber rune", 1)[0];
	Fields fields;
	fields.quality = Rare;
	CHECK(Picked(fields, berserker, LimitsOf(&axe)).quality == Rare);
	CHECK(Picked(fields, ber, LimitsOf(&rune)).quality == Normal);
	fields.quality = Unique;
	CHECK(Picked(fields, berserker, LimitsOf(&axe)).quality == Normal);
}

TEST_CASE("A ring is never plain, so one picked is magic and not identified yet") {
	const ItemDescription::Base ring = Base("ring", false, 0, 0);
	const Choice picked = *Find(Choices(), "ring", 1)[0];
	REQUIRE(picked.code == "rin");
	CHECK(Picked(Fields(), picked, LimitsOf(&ring)).quality == Magic);
	Fields fields;
	fields.quality = Rare;
	CHECK(Picked(fields, picked, LimitsOf(&ring)).quality == Rare);

	const Fields made = FieldsOf(Changed("", [&](Fields& now) {
		now = Picked(now, picked, LimitsOf(&ring));
	}));
	CHECK(made.quality == Magic);
	CHECK_FALSE(made.identified);
}
