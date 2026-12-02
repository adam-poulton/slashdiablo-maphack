#include "doctest.h"
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "ItemFilter.h"
#include "ItemSample.h"
#include "LabelTokens.h"

/*
 * The tokens a label is offered, and how the one being typed is found.
 */

using namespace LabelTokens;

namespace {
	std::vector<std::string> Keys(const std::vector<const Token*>& tokens) {
		std::vector<std::string> keys;
		for (const Token* token : tokens)
			keys.push_back(token->key);
		return keys;
	}

	const Token* Find(const std::string& key) {
		for (const Token& token : All())
			if (key == token.key)
				return &token;
		return NULL;
	}

	bool Has(const std::vector<std::string>& keys, const std::string& key) {
		return std::find(keys.begin(), keys.end(), key) != keys.end();
	}
}

TEST_CASE("Every colour the game swaps in is offered as a colour") {
	ActionReplace colors[] = { COLOR_REPLACEMENTS };
	for (const ActionReplace& color : colors) {
		const Token* token = Find(color.key);
		REQUIRE_MESSAGE(token, color.key);
		CHECK(token->kind == Colour);
	}
}

TEST_CASE("A colour has the map's colour for it, and nothing else has one") {
	for (const Token& token : All())
		CHECK_MESSAGE((MapColor(token) >= 0) == (token.kind == Colour), token.key);
	const Token* black = Find("BLACK");
	REQUIRE(black);
	CHECK(MapColor(*black) == 0x00);
}

TEST_CASE("Every token a made-up item fills is offered") {
	ConditionRows::Rows rows;
	ItemSample::Sample sample(rows, [](const std::string&) { return (ItemAttributes*)NULL; });
	for (const std::pair<const std::string, std::string>& value : sample.Values())
		CHECK_MESSAGE(Find(value.first), value.first);
}

TEST_CASE("Every token has something to say for itself") {
	for (const Token& token : All())
		CHECK_MESSAGE(std::string(token.help).length() > 0, token.key);
}

TEST_CASE("A token is written in percent signs, and a stat's caret waits for its number") {
	const Token* name = Find("NAME");
	REQUIRE(name);
	CHECK(name->Written() == "%NAME%");
	CHECK(name->Shown() == "%NAME%");
	CHECK(name->Caret() == 6);

	const Token* stat = Find("STAT-");
	REQUIRE(stat);
	CHECK(stat->Written() == "%STAT-%");
	CHECK(stat->Shown() == "%STAT-n%");
	CHECK(stat->Caret() == 6);
}

TEST_CASE("The token being typed is found from its opening percent sign") {
	Typed typed;

	SUBCASE("a sign on its own") {
		REQUIRE(TypedAt("%", 1, typed));
		CHECK(typed.from == 0);
		CHECK(typed.length == 1);
		CHECK(typed.word == "");
	}
	SUBCASE("a word after it") {
		REQUIRE(TypedAt("Eth %GR", 7, typed));
		CHECK(typed.from == 4);
		CHECK(typed.length == 3);
		CHECK(typed.word == "GR");
	}
	SUBCASE("after a finished token") {
		REQUIRE(TypedAt("%RED%%IL", 8, typed));
		CHECK(typed.from == 5);
		CHECK(typed.word == "IL");
	}
	SUBCASE("the run takes in the rest of the word and its closing sign") {
		REQUIRE(TypedAt("%NA%x", 2, typed));
		CHECK(typed.from == 0);
		CHECK(typed.length == 4);
		CHECK(typed.word == "N");
	}
	SUBCASE("a stat's number is part of the word") {
		REQUIRE(TypedAt("%STAT-19", 8, typed));
		CHECK(typed.word == "STAT-19");
	}
}

TEST_CASE("No token is being typed outside one") {
	Typed typed;
	CHECK_FALSE(TypedAt("", 0, typed));
	CHECK_FALSE(TypedAt("NAME", 4, typed));
	CHECK_FALSE(TypedAt("%NAME% ", 7, typed));
	// Just after the sign that closes a token.
	CHECK_FALSE(TypedAt("%NAME%", 6, typed));
	CHECK_FALSE(TypedAt("%RED%T1", 7, typed));
	CHECK_FALSE(TypedAt("%NAME", 9, typed));
}

TEST_CASE("Tokens are offered best match first, in any case") {
	SUBCASE("nothing typed offers all of them, in order") {
		std::vector<const Token*> all = Matching("", InLabel);
		REQUIRE(all.size() == All().size());
		CHECK(all.front() == &All().front());
	}
	SUBCASE("those that start with it come first") {
		std::vector<std::string> keys = Keys(Matching("gr", InLabel));
		REQUIRE(keys.size() == 4);
		CHECK(keys[0] == "GREEN");
		CHECK(keys[1] == "GRAY");
		CHECK(keys[2] == "DARK_GREEN");
		CHECK(keys[3] == "LIGHT_GRAY");
	}
	SUBCASE("then those with it anywhere") {
		std::vector<std::string> keys = Keys(Matching("LVL", InLabel));
		REQUIRE(keys.size() == 4);
		CHECK(keys[0] == "LVLREQ");
		CHECK(Has(keys, "ILVL"));
		CHECK(Has(keys, "ALVL"));
		CHECK(Has(keys, "CRAFTALVL"));
	}
	SUBCASE("a name is the best match for itself") {
		std::vector<std::string> keys = Keys(Matching("NAME", InLabel));
		REQUIRE(keys.size() == 3);
		CHECK(keys[0] == "NAME");
	}
	SUBCASE("nothing matches a word no token has") {
		CHECK(Matching("QQ", InLabel).empty());
		CHECK(Matching("STAT-19", InLabel).empty());
	}
}

TEST_CASE("A stat's token is told by its STAT-, and what follows is what finds the stat") {
	std::string typed;
	REQUIRE(TypingStat("STAT-", typed));
	CHECK(typed == "");
	REQUIRE(TypingStat("stat-19", typed));
	CHECK(typed == "19");
	REQUIRE(TypingStat("STAT-fire", typed));
	CHECK(typed == "fire");
	CHECK_FALSE(TypingStat("STAT", typed));
	CHECK_FALSE(TypingStat("ST", typed));
	CHECK_FALSE(TypingStat("NAME", typed));
	CHECK(Find("STAT-")->Unfinished());
	CHECK_FALSE(Find("NAME")->Unfinished());
}

TEST_CASE("Stats are offered by the start of their number, or by their words") {
	const std::vector<LabelTokens::StatEntry> stats = {
		{ 0, "Strength", "strength" },
		{ 1, "Energy", "energy" },
		{ 7, "Life", "maxhp" },
		{ 19, "Attack Rating", "tohit" },
		{ 39, "Fire Resist", "fireresist" },
		{ 79, "Extra Gold from Monsters", "item_goldbonus" },
		{ 194, "Sockets", "item_numsockets" },
	};
	auto numbers = [](const std::vector<const LabelTokens::StatEntry*>& found) {
		std::vector<int> each;
		for (const LabelTokens::StatEntry* entry : found)
			each.push_back(entry->number);
		return each;
	};

	SUBCASE("nothing typed offers every stat, by number") {
		CHECK(numbers(MatchingStats("", stats)) == std::vector<int>({ 0, 1, 7, 19, 39, 79, 194 }));
	}
	SUBCASE("digits are the start of a number") {
		CHECK(numbers(MatchingStats("1", stats)) == std::vector<int>({ 1, 19, 194 }));
		CHECK(numbers(MatchingStats("19", stats)) == std::vector<int>({ 19, 194 }));
		CHECK(numbers(MatchingStats("39", stats)) == std::vector<int>({ 39 }));
		CHECK(MatchingStats("5", stats).empty());
	}
	SUBCASE("words find a label's start first, then a word's, then anywhere") {
		CHECK(numbers(MatchingStats("go", stats)) == std::vector<int>({ 79 }));
		CHECK(numbers(MatchingStats("r", stats)) == std::vector<int>({ 19, 39, 0, 1, 79 }));
		CHECK(numbers(MatchingStats("LIFE", stats)) == std::vector<int>({ 7 }));
	}
	SUBCASE("and the table's name for a stat finds it") {
		CHECK(numbers(MatchingStats("maxhp", stats)) == std::vector<int>({ 7 }));
		CHECK(numbers(MatchingStats("numsock", stats)) == std::vector<int>({ 194 }));
	}
	CHECK(WrittenStat(39) == "%STAT-39%");
}

TEST_CASE("A description is not offered the name, which stands for nothing there") {
	CHECK_FALSE(Has(Keys(Matching("", InDescription)), "NAME"));
	CHECK(Has(Keys(Matching("", InDescription)), "BASENAME"));
	CHECK(Has(Keys(Matching("", InLabel)), "NAME"));
}
