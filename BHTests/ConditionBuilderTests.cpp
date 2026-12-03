#include "doctest.h"
#include <string>
#include "ConditionBuilder.h"

/*
 * A condition as a list of the things it asks, which can hold other lists.
 */

using namespace ConditionBuilder;

namespace {

// Read and written again, which is what looking at a condition and changing
// nothing must not change the meaning of.
std::string Round(const std::string& condition) {
	return Write(Read(condition));
}

}  // namespace

TEST_CASE("No condition is a list of everything with nothing in it") {
	Node top = Read("");
	CHECK(top.type == Node::All);
	CHECK(top.children.empty());
	CHECK(Write(top) == "");
}

TEST_CASE("Each thing asked is a term of its kind") {
	Node top = Read("(rin OR amu) UNI !ETH SOCK>1 SOCK<5 FCR>19");
	REQUIRE(top.type == Node::All);
	REQUIRE(top.children.size() == 5);

	CHECK(top.children[0].kind == Items);
	CHECK(Words(top.children[0]) == "rin amu");
	CHECK(top.children[1].kind == Quality);
	CHECK(Options(Quality)[Chosen(top.children[1])] == "Unique");
	CHECK(top.children[2].kind == Ethereal);
	CHECK(Options(Ethereal)[Chosen(top.children[2])] == "No");

	// The two ends of a range are one term.
	CHECK(top.children[3].kind == Sockets);
	int* min = NULL;
	int* max = NULL;
	REQUIRE(Ends(top.children[3], min, max));
	CHECK(*min == 2);
	CHECK(*max == 4);

	CHECK(top.children[4].kind == Stat);
	REQUIRE(top.children[4].asks.stats.size() == 1);
	CHECK(top.children[4].asks.stats[0].what == "FCR");

	CHECK(Write(top) == "(rin OR amu) UNI !ETH SOCK>1 SOCK<5 FCR>19");
}

TEST_CASE("One thing asked is a list of everything holding it") {
	Node top = Read("UNI");
	CHECK(top.type == Node::All);
	REQUIRE(top.children.size() == 1);
	CHECK(top.children[0].kind == Quality);
	CHECK(Write(top) == "UNI");

	top = Read("rin OR amu");
	CHECK(top.type == Node::All);
	REQUIRE(top.children.size() == 1);
	CHECK(top.children[0].kind == Items);
	CHECK(Write(top) == "rin OR amu");
}

TEST_CASE("Alternatives are a list of anything") {
	Node top = Read("UNI OR SET");
	CHECK(top.type == Node::Any);
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[0].kind == Quality);
	CHECK(top.children[1].kind == Quality);
	CHECK(Write(top) == "UNI OR SET");
}

TEST_CASE("A list holds lists") {
	Node top = Read("RARE (FCR>19 OR FHR>19)");
	REQUIRE(top.type == Node::All);
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[0].kind == Quality);
	const Node& either = top.children[1];
	CHECK(either.type == Node::Any);
	REQUIRE(either.children.size() == 2);
	CHECK(either.children[0].kind == Stat);
	CHECK(either.children[1].asks.stats[0].what == "FHR");
	CHECK(Write(top) == "RARE (FCR>19 OR FHR>19)");

	CHECK(Round("(UNI rin) OR (SET amu)") == "(UNI rin) OR (SET amu)");
	CHECK(Round("UNI (rin OR (SET amu))") == "UNI (rin OR (SET amu))");
}

TEST_CASE("A range among alternatives keeps both its ends together") {
	Node top = Read("(SOCK>1 SOCK<5) OR ETH");
	REQUIRE(top.type == Node::Any);
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[0].type == Node::Term);
	CHECK(top.children[0].kind == Sockets);
	CHECK(Write(top) == "(SOCK>1 SOCK<5) OR ETH");
}

TEST_CASE("The items it must not be are one term wherever they are written") {
	Node top = Read("!rin UNI !amu");
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[0].kind == NotItems);
	CHECK(Words(top.children[0]) == "rin amu");
	CHECK(Write(top) == "!rin !amu UNI");

	// Among alternatives each is its own.
	top = Read("!rin OR !amu");
	CHECK(top.type == Node::Any);
	CHECK(top.children.size() == 2);
}

TEST_CASE("What no kind holds is kept as it is written") {
	Node top = Read("UNI !(rin OR amu) GOLD>500");
	REQUIRE(top.children.size() == 3);
	CHECK(top.children[1].kind == Written);
	CHECK(top.children[1].asks.more == "!(rin OR amu)");
	// A number asked of anything is a stat.
	CHECK(top.children[2].kind == Stat);
	CHECK(Write(top) == "UNI !(rin OR amu) GOLD>500");
}

TEST_CASE("Text that cannot be read is one term, and is written as it was") {
	Node top = Read("(UNI");
	REQUIRE(top.children.size() == 1);
	CHECK(top.children[0].kind == Written);
	CHECK(Write(top) == "(UNI");
}

TEST_CASE("A term that asks nothing yet and a list holding nothing are left out") {
	Node top = Read("UNI");
	Path range = Add(top, Path(), NewTerm(Sockets));
	CHECK_FALSE(Says(*At(top, range)));
	Path inner = Add(top, Path(), NewList(Node::Any));
	Add(top, inner, NewTerm(Stat));
	CHECK(Write(top) == "UNI");

	int* min = NULL;
	int* max = NULL;
	REQUIRE(Ends(*At(top, range), min, max));
	*min = 3;
	CHECK(Says(*At(top, range)));
	CHECK(Write(top) == "UNI SOCK>2");
}

TEST_CASE("A term is added asking the first of what its kind chooses between") {
	Node top = NewList(Node::All);
	Path quality = Add(top, Path(), NewTerm(Quality));
	Add(top, Path(), NewTerm(Ethereal));
	Add(top, Path(), NewTerm(GameType));
	CHECK(Write(top) == "NMAG ETH !CLASSIC");

	Choose(*At(top, quality), 4);
	CHECK(Chosen(*At(top, quality)) == 4);
	CHECK(Write(top) == "UNI ETH !CLASSIC");
}

TEST_CASE("A character's class is picked by name, and any of several is a list") {
	CHECK(Options(CharClass).size() == ConditionRows::CharClassChoices);
	Node top = Read("SOR !SORCERESS");
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[1].kind == CharClass);
	CHECK(Options(CharClass)[Chosen(top.children[1])] == "Not Sorceress");

	// More than one it must not be are terms beside each other.
	top = Read("!DRUID !PALADIN");
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[0].kind == CharClass);
	CHECK(top.children[1].kind == CharClass);

	top = Read("UNI (SORCERESS OR NECROMANCER)");
	REQUIRE(top.children.size() == 2);
	CHECK(top.children[1].type == Node::Any);
	REQUIRE(top.children[1].children.size() == 2);
	CHECK(top.children[1].children[0].kind == CharClass);
	CHECK(top.children[1].children[1].kind == CharClass);
}

TEST_CASE("A list built by hand is written with its own brackets") {
	Node top = NewList(Node::All);
	Add(top, Path(), NewTerm(Quality));
	Path either = Add(top, Path(), NewList(Node::Any));
	Path items = Add(top, either, NewTerm(Items));
	Words(*At(top, items)) = "rin amu";
	Path eth = Add(top, either, NewTerm(Ethereal));
	CHECK(Write(top) == "NMAG ((rin OR amu) OR ETH)");
	CHECK(Read(Write(top)) == top);

	// A list left holding one thing is that thing.
	Remove(top, eth);
	CHECK(Write(top) == "NMAG (rin OR amu)");

	// The top cannot be taken out, and a path to nowhere changes nothing.
	Remove(top, Path());
	Remove(top, Path({ 7 }));
	CHECK(Add(top, Path({ 0 }), NewTerm(Stat)) == Path({ 0 }));
	CHECK(Write(top) == "NMAG (rin OR amu)");
}

TEST_CASE("Reading and writing again leaves what is asked as it was") {
	const char* const conditions[] = {
		"rin",
		"(rin OR amu) UNI",
		"(NORM OR EXC) !SUP ID !RW",
		"RUNE>28 RUNE<32",
		"GEM=5 GEMTYPE=3",
		"!CLASSIC FILTLVL>1 CLVL<30 DIFF=2",
		"RARE FOOLS !DRUID !PALADIN",
		"UNI (SORCERESS OR NECROMANCER) !FOOLS",
		"MAG !ID (NORM OR EXC)",
		"(EXC OR ELT) ETH SOCK=4",
		"LRES+FRES+CRES>60",
		"(RARE OR CRAFT) (FCR>9 OR (LIFE>30 MANA>30))",
	};
	for (const std::string condition : conditions) {
		CAPTURE(condition);
		CHECK(Round(condition) == condition);
		CHECK(Read(Round(condition)) == Read(condition));
	}
}
