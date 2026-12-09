#include "doctest.h"
#include <algorithm>
#include <string>
#include <vector>
#include "Catalogue/AffixCatalogue.h"
#include "TableFixture.h"
#include "TableReader.h"

/*
 * What the affixes catalogue makes of MagicPrefix.txt and MagicSuffix.txt,
 * stood up from fixtures with no game running.
 *
 * An affix name spells many rows, so an affix under test is named by its code
 * and the level it starts rolling from together, which is what tells the eight
 * "Serpent's" apart. The lines are asserted whole, as the player reads them.
 *
 * The realm tables are hand written rather than the game's: they carry the rows
 * a shipped table does not, which is a divider granting nothing, a row the
 * realm has turned off, and a table whose spawnable column has been dropped
 * altogether.
 */

using Catalogue::Source;

namespace {

const char* kRealmPrefix = "BHTests/fixtures/tables/RealmMagicPrefix.txt";
const char* kUnflaggedPrefix = "BHTests/fixtures/tables/UnflaggedMagicPrefix.txt";

const Source& At(const std::vector<Source>& sources, const std::string& code,
		int level) {
	for (unsigned int i = 0; i < sources.size(); i++) {
		if (sources[i].code.compare(code) == 0 && sources[i].level == level)
			return sources[i];
	}
	REQUIRE_MESSAGE(false, "not in the fixture: " << code << " at " << level);
	return sources[0];
}

const Source& Prefix(const std::string& code, int level) {
	TableFixture::Load();
	return At(AffixCatalogue::Prefixes(), code, level);
}

const Source& Suffix(const std::string& code, int level) {
	TableFixture::Load();
	return At(AffixCatalogue::Suffixes(), code, level);
}

std::vector<Source> ReadTable(const char* path, int rows) {
	TableFixture::Load();
	Table table(path);
	REQUIRE_MESSAGE(table.size() == rows,
		"fixture not found, run the tests from the repository root: "
		<< std::string(path));
	return AffixCatalogue::Read(table);
}

std::vector<std::string> Codes(const std::vector<Source>& sources) {
	std::vector<std::string> codes;
	for (unsigned int i = 0; i < sources.size(); i++)
		codes.push_back(sources[i].code);
	return codes;
}

bool Holds(const std::vector<Source>& sources, const std::string& code, int level) {
	for (unsigned int i = 0; i < sources.size(); i++) {
		if (sources[i].code.compare(code) == 0 && sources[i].level == level)
			return true;
	}
	return false;
}

bool Holds(const std::vector<std::string>& names, const std::string& name) {
	return std::find(names.begin(), names.end(), name) != names.end();
}

// The first row of a table spelling a code at a level, whether or not the game
// rolls it.
int RowOf(Table& table, const std::string& code, int level) {
	for (int row = 0; row < table.size(); row++) {
		JSONObject* entry = table.entryAt(row);
		if (entry && entry->getString("Name").compare(code) == 0 &&
				atoi(entry->getString("level").c_str()) == level)
			return row;
	}
	return -1;
}

}  // namespace

TEST_CASE("an affix reads as the game words it") {
	SUBCASE("a prefix granting one thing") {
		CHECK(Prefix("Garnet", 18).lines ==
			std::vector<std::string>({ "Fire Resist +21-30%" }));
	}

	SUBCASE("a suffix granting one thing") {
		CHECK(Suffix("of Wizardry", 31).lines ==
			std::vector<std::string>({ "+16-20 to Energy" }));
	}

	SUBCASE("an affix granting two things, in the order the game shows them") {
		CHECK(Suffix("of Incineration", 43).lines == std::vector<std::string>({
			"+10-20 to Minimum Fire Damage",
			"+21-75 to Maximum Fire Damage",
		}));
	}
}

TEST_CASE("an affix is called what the player reads, not what the table keys it by") {
	const Source& fiery = Prefix("Ember", 25);
	CHECK(fiery.code == "Ember");
	CHECK(fiery.name == "Fiery");

	// A magic item is the one thing an affix names on its own, and blue is how
	// the game draws that.
	CHECK(fiery.rarity == RarityMagic);
}

TEST_CASE("an affix carries what it rolls on and from what level") {
	SUBCASE("the kinds of base it is allowed on") {
		CHECK(Prefix("Bahamut's", 45).itemType ==
			"Staves And Rods, Ring, Amulet, Orb, Circlet");
	}

	SUBCASE("down to the ones it is not, which the broader kind would include") {
		CHECK(Prefix("Garnet", 55).itemType == "Weapon (not Orb)");
		CHECK(Suffix("of Incineration", 43).itemType ==
			"Melee Weapon (not Wand, Orb)");
	}

	SUBCASE("every kind of base that comes to, without the ones carved out") {
		const Source& lizards = Prefix("Lizard's", 3);
		CHECK(lizards.itemType ==
			"Any Armor, Ring, Amulet, Staves And Rods, Orb (not Boots, Gloves)");
		CHECK(Holds(lizards.itemTypeNames, "Any Armor"));
		CHECK(Holds(lizards.itemTypeNames, "Helm"));
		// A circlet is a helm, which is armour.
		CHECK(Holds(lizards.itemTypeNames, "Circlet"));
		CHECK(Holds(lizards.itemTypeNames, "Wand"));
		CHECK(Holds(lizards.itemTypeNames, "Ring"));
		CHECK_FALSE(Holds(lizards.itemTypeNames, "Gloves"));
		CHECK_FALSE(Holds(lizards.itemTypeNames, "Boots"));
		CHECK_FALSE(Holds(lizards.itemTypeNames, "Sword"));
	}

	SUBCASE("the level it starts rolling from and the level it asks of a character") {
		const Source& garnet = Prefix("Garnet", 55);
		CHECK(garnet.level == 55);
		CHECK(garnet.requiredLevel == 41);
	}

	SUBCASE("the one class that can carry it, where only a class rolls it") {
		// Said as a note rather than as a kind of base, since a Large Charm is
		// a Large Charm whoever picks it up.
		const Source& fletcher = Prefix("Fletcher's", 50);
		CHECK(fletcher.itemType == "Large Charm");
		CHECK(fletcher.notes == std::vector<std::string>({ "(Amazon Only)" }));

		// Every other affix says nothing about a class, having none.
		CHECK(Prefix("Bahamut's", 45).notes.empty());
	}

	SUBCASE("the same affix at another band of levels is a source of its own") {
		CHECK(Prefix("Garnet", 18).requiredLevel == 13);
		CHECK(Prefix("Garnet", 18).itemType == "Any Armor, Ring, Amulet, Orb, Circlet");
	}

	SUBCASE("the level the game stops rolling it at, where it makes way for a stronger one") {
		CHECK(Prefix("Tireless", 1).maxLevel == 5);
		CHECK(Prefix("Tireless", 6).maxLevel == 0);
	}

	SUBCASE("whether only a magic item carries it") {
		CHECK(Prefix("Bahamut's", 45).magicOnly);
		CHECK_FALSE(Prefix("Garnet", 18).magicOnly);
	}
}

TEST_CASE("a kind of base the game has no such kind of is not one an affix rolls on") {
	TableFixture::Load();
	// MagicPrefix.txt gives these "staff" where the kind is "staf".
	bool found = false;
	for (const Catalogue::Source& source : AffixCatalogue::Prefixes()) {
		if (source.code != "Burning" || source.level != 20)
			continue;
		found = true;
		CHECK(source.itemType == "Orb, Amulet, Circlet");
	}
	CHECK(found);
}

TEST_CASE("both tables are read for the affixes the game rolls") {
	TableFixture::Load();
	CHECK(AffixCatalogue::Prefixes().size() == 501);
	CHECK(AffixCatalogue::Suffixes().size() == 465);
	CHECK(AffixCatalogue::Loaded());

	SUBCASE("which leaves out the ones the table keeps at a frequency of none") {
		// Every "Burgundy" is one the expansion replaced.
		CHECK_FALSE(Holds(AffixCatalogue::Prefixes(), "Burgundy", 12));
		CHECK_FALSE(Holds(AffixCatalogue::Prefixes(), "Burgundy", 35));
	}

	SUBCASE("and the ones asking for a level no affix level reaches") {
		CHECK(Holds(AffixCatalogue::Suffixes(), "of Vita", 91));
		CHECK_FALSE(Holds(AffixCatalogue::Suffixes(), "of Vita", 110));
	}
}

TEST_CASE("a row is read by its place whether or not the game rolls it") {
	TableFixture::Load();
	Source crimson;
	REQUIRE(AffixCatalogue::ReadRow(Tables::MagicPrefix,
		RowOf(Tables::MagicPrefix, "Crimson", 5), crimson));
	CHECK(crimson.lines == std::vector<std::string>({ "Fire Resist +5-10%" }));

	// The shipped table lists "amul" in two of this row's seven columns, and a
	// kind named twice is said once.
	CHECK(crimson.itemType == "Any Armor, Staves And Rods, Missile Weapon, Ring, Amulet");

	Source none;
	CHECK_FALSE(AffixCatalogue::ReadRow(Tables::MagicPrefix, -1, none));
}

TEST_CASE("a table says which rows are rolled only by the columns it carries") {
	// The divider and the row the realm turned off are both left out, which
	// leaves the one affix the table really carries. The blank row the table is
	// padded with never reaches the catalogue at all. The table has no frequency
	// column, so no row is left out for want of one.
	std::vector<Source> realm = ReadTable(kRealmPrefix, 3);
	CHECK(Codes(realm) == std::vector<std::string>({ "Realmish" }));

	REQUIRE(realm.size() == 1);
	const Source& realmish = realm[0];
	CHECK(realmish.level == 5);
	CHECK(realmish.requiredLevel == 3);
	CHECK(realmish.itemType == "Weapon (not Bow)");
	CHECK(realmish.lines == std::vector<std::string>({ "+10-20 to Strength" }));

	// A table with no spawnable column at all says nothing about what the game
	// rolls, so every row granting something is read rather than none of them.
	CHECK(Codes(ReadTable(kUnflaggedPrefix, 3)) ==
		std::vector<std::string>({ "Realmish", "Withdrawn" }));
}
