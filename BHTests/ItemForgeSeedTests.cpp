#include "doctest.h"
#include <string>
#include <vector>
#include "Catalogue/BaseItemCatalogue.h"
#include "Catalogue/SetCatalogue.h"
#include "Catalogue/UniqueCatalogue.h"
#include "ConditionRows.h"
#include "ItemFilter.h"
#include "ItemForgeSeed.h"
#include "TableFixture.h"

/*
 * A rule started from something in the catalogues.
 */

using Catalogue::Source;
using ItemForge::SeedRule;

namespace {

Source Made(const std::string& name, const std::string& baseCode, ItemRarity rarity) {
	Source source;
	source.name = name;
	source.baseCode = baseCode;
	source.rarity = rarity;
	return source;
}

}  // namespace

TEST_CASE("A unique and a set piece ask for their base and their quality") {
	std::vector<Source> uniques = { Made("Harlequin Crest", "uap", RarityUnique) };
	ItemForge::Rule rule = SeedRule(uniques[0], uniques);
	ConditionRows::Rows rows = ConditionRows::Read(rule.condition);
	CHECK(rows.items == "uap");
	CHECK(rows.quality == ConditionRows::Unique);
	CHECK(rows.stats.empty());
	CHECK(rows.more.empty());
	CHECK(rule.name == "Harlequin Crest");
	CHECK_FALSE(rule.enabled);
	CHECK_FALSE(rule.hide);

	std::vector<Source> pieces = { Made("Tal Rasha's Horadric Crest", "xsk", RaritySet) };
	rule = SeedRule(pieces[0], pieces);
	rows = ConditionRows::Read(rule.condition);
	CHECK(rows.items == "xsk");
	CHECK(rows.quality == ConditionRows::Set);
	CHECK(rule.name == "Tal Rasha's Horadric Crest");
}

TEST_CASE("A rule that matches others made on the same base is not named for one of them") {
	std::vector<Source> uniques = { Made("Nagelring", "rin", RarityUnique),
		Made("The Stone of Jordan", "rin", RarityUnique),
		Made("Harlequin Crest", "uap", RarityUnique) };
	CHECK(SeedRule(uniques[0], uniques).name.empty());
	CHECK(SeedRule(uniques[1], uniques).name.empty());
	CHECK(SeedRule(uniques[2], uniques).name == "Harlequin Crest");
}

TEST_CASE("A base asks for itself in any quality, and goes by what it asks") {
	std::vector<Source> bases = { Made("Shako", "uap", RarityNormal) };
	ItemForge::Rule rule = SeedRule(bases[0], bases);
	CHECK(rule.condition == "uap");
	CHECK(rule.name.empty());
	CHECK_FALSE(rule.enabled);
}

TEST_CASE("Every unique, set piece and base the tables hold starts a rule that can be read") {
	TableFixture::Load();
	ItemForge::Filter filter;
	ItemForge::Group group;
	for (const std::vector<Source>* catalogue : { &UniqueCatalogue::Sources(),
			&SetCatalogue::Pieces(), &BaseItemCatalogue::Sources() }) {
		REQUIRE_FALSE(catalogue->empty());
		for (const Source& source : *catalogue) {
			ItemForge::Rule rule = SeedRule(source, *catalogue);
			INFO("source: " << source.name << " condition: " << rule.condition);
			CHECK(ConditionRows::Read(rule.condition).items == source.baseCode);
			group.rules.push_back(rule);
		}
	}
	filter.groups.push_back(group);

	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	CHECK(ItemForge::Compiled(filter, settings).Problems().empty());
}
