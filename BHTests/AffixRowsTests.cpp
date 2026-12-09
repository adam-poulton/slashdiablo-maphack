#include "doctest.h"
#include <algorithm>
#include <string>
#include <vector>
#include "Catalogue/AffixCatalogue.h"
#include "Modules/Codex/AffixRows.h"
#include "TableFixture.h"

/*
 * What the Affixes panel lists and what a search leaves of it, over the
 * catalogue stood up from the fixture tables.
 */

using AffixRows::Row;

namespace {

const std::vector<Row>& Rows() {
	TableFixture::Load();
	static const std::vector<Row> rows = AffixRows::Every(AffixCatalogue::Prefixes(),
		AffixCatalogue::Suffixes());
	return rows;
}

std::vector<unsigned int> Found(unsigned int kind, const std::string& search) {
	return AffixRows::Matching(Rows(), kind, search);
}

// Whether a search leaves the affix spelled a code at a level.
bool Finds(const std::string& search, const std::string& code, int level) {
	for (unsigned int place : Found(AffixRows::Both, search)) {
		const Catalogue::Source& source = *Rows()[place].source;
		if (source.code == code && source.level == level)
			return true;
	}
	return false;
}

}  // namespace

TEST_CASE("every prefix is listed and then every suffix") {
	const std::vector<Row>& rows = Rows();
	const size_t prefixes = AffixCatalogue::Prefixes().size();
	REQUIRE(rows.size() == prefixes + AffixCatalogue::Suffixes().size());

	CHECK(rows.front().prefix);
	CHECK(rows.front().source == &AffixCatalogue::Prefixes().front());
	CHECK(rows[prefixes - 1].prefix);
	CHECK_FALSE(rows[prefixes].prefix);
	CHECK(rows[prefixes].source == &AffixCatalogue::Suffixes().front());
}

TEST_CASE("the kind chosen is the kind listed") {
	CHECK(Found(AffixRows::Both, "").size() == Rows().size());
	CHECK(Found(AffixRows::Prefixes, "").size() == AffixCatalogue::Prefixes().size());
	CHECK(Found(AffixRows::Suffixes, "").size() == AffixCatalogue::Suffixes().size());

	for (unsigned int place : Found(AffixRows::Suffixes, "fire"))
		CHECK_FALSE(Rows()[place].prefix);
}

TEST_CASE("an affix is found by its name, by what it grants and by where it rolls") {
	SUBCASE("its name, as the player reads it and not as the table keys it") {
		CHECK(Finds("fiery", "Ember", 25));
		CHECK_FALSE(Finds("ember", "Ember", 25));
	}

	SUBCASE("what it grants") {
		CHECK(Finds("fire resist", "Garnet", 18));
		CHECK_FALSE(Finds("cold resist", "Garnet", 18));
	}

	SUBCASE("several words in any order, each of them somewhere in the row") {
		CHECK(Finds("ring resist fire", "Garnet", 18));
		CHECK_FALSE(Finds("ring resist fire sword", "Garnet", 18));
	}

	SUBCASE("whether it goes in front of the name or behind") {
		CHECK(Finds("prefix garnet", "Garnet", 18));
		CHECK_FALSE(Finds("suffix garnet", "Garnet", 18));
	}

	SUBCASE("the class that alone carries it") {
		CHECK(Finds("amazon", "Fletcher's", 50));
	}
}

TEST_CASE("a kind of base finds the affixes that reach it") {
	SUBCASE("under a broader kind the table names") {
		// Any armour, so a helm, and a circlet with it.
		CHECK(Finds("helm", "Lizard's", 3));
		CHECK(Finds("circlet", "Lizard's", 3));
	}

	SUBCASE("and not where the table carves it back out") {
		CHECK_FALSE(Finds("gloves", "Lizard's", 3));
		CHECK_FALSE(Finds("boots", "Lizard's", 3));
	}

	SUBCASE("nor a kind it never reached") {
		CHECK_FALSE(Finds("sword", "Lizard's", 3));
	}
}

TEST_CASE("the rows are narrowed to the kinds of base chosen") {
	const std::vector<Row>& rows = Rows();
	auto reaches = [&](const std::vector<std::string>& types, const std::string& code, int level) {
		for (unsigned int place : AffixRows::Matching(rows, AffixRows::Both, "", types)) {
			if (rows[place].source->code == code && rows[place].source->level == level)
				return true;
		}
		return false;
	};

	SUBCASE("the kinds offered are the ones a row names, once each and in order") {
		const std::vector<std::string> types = AffixRows::BaseTypes(rows);
		CHECK(std::is_sorted(types.begin(), types.end()));
		CHECK(std::adjacent_find(types.begin(), types.end()) == types.end());
		CHECK(std::find(types.begin(), types.end(), "Gloves") != types.end());
		CHECK(std::find(types.begin(), types.end(), "Any Armor") != types.end());

		// Every one of them is said in some row's "Rolls on".
		for (const std::string& type : types) {
			bool named = false;
			for (const Row& row : rows)
				named = named || row.source->itemType.find(type) != std::string::npos;
			CHECK_MESSAGE(named, type);
		}
	}

	SUBCASE("a kind leaves the affixes that reach it") {
		CHECK(reaches({ "Helm" }, "Lizard's", 3));
		CHECK_FALSE(reaches({ "Gloves" }, "Lizard's", 3));
	}

	SUBCASE("several kinds leave what reaches any of them") {
		CHECK(reaches({ "Gloves", "Helm" }, "Lizard's", 3));
		const size_t gloves = AffixRows::Matching(rows, AffixRows::Both, "", { "Gloves" }).size();
		const size_t either = AffixRows::Matching(rows, AffixRows::Both, "", { "Gloves", "Helm" }).size();
		CHECK(gloves > 0);
		CHECK(either > gloves);
		CHECK(either < rows.size());
	}

	SUBCASE("and a search narrows what is left") {
		for (unsigned int place : AffixRows::Matching(rows, AffixRows::Suffixes, "fire", { "Gloves" })) {
			CHECK_FALSE(rows[place].prefix);
			CHECK(rows[place].search.find("fire") != std::string::npos);
		}
	}
}

TEST_CASE("a search nothing has leaves nothing") {
	CHECK(Found(AffixRows::Both, "no affix is called this").empty());
}

TEST_CASE("the levels an affix rolls at are said as a range where it stops") {
	TableFixture::Load();
	Catalogue::Source source;
	source.level = 45;
	CHECK(AffixRows::LevelText(source) == "45");

	source.level = 1;
	source.maxLevel = 7;
	CHECK(AffixRows::LevelText(source) == "1-7");
}
