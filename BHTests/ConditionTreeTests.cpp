#include "doctest.h"
#include <fstream>
#include <sstream>
#include <string>
#include <typeinfo>
#include <vector>
#include "ConditionTree.h"
#include "ItemFilter.h"

/*
 * A condition read as a tree and written back.
 *
 * The tree is only worth having if it reads a condition the way the filter
 * does, so the last test here puts every condition in the filter BH ships with
 * through both and holds them to the same answer.
 */

using namespace ConditionTree;

namespace {

Node Read(const std::string& text) {
	Node node;
	std::string error;
	bool whole = Parse(text, node, &error);
	INFO("condition: " << text << " error: " << error);
	REQUIRE(whole);
	return node;
}

std::string Problem(const std::string& text) {
	Node node;
	std::string error;
	CHECK_FALSE(Parse(text, node, &error));
	return error;
}

Node Both(Node::Kind kind, const Node& first, const Node& second) {
	std::vector<Node> children;
	children.push_back(first);
	children.push_back(second);
	return Node(kind, children);
}

Node Negated(const Node& inner) {
	std::vector<Node> children;
	children.push_back(inner);
	return Node(Node::Not, children);
}

// The order the filter judges a condition in, as the kind of each step: what
// reading the text the filter's own way comes to.
std::vector<std::string> Judged(const std::string& text) {
	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;

	LastConditionType = CT_None;
	std::vector<Condition*> raw;
	std::stringstream words(text);
	std::string word;
	while (words >> word)
		Condition::BuildConditions(raw, word, settings);

	std::vector<std::string> steps;
	{
		Rule rule(raw, NULL);
		for (Condition* condition : rule.conditions)
			steps.push_back(typeid(*condition).name());
	}
	for (Condition* condition : raw)
		delete condition;
	return steps;
}

}  // namespace

TEST_CASE("No text is no condition") {
	CHECK(Read("") == Node());
	CHECK(Read("   ") == Node());
	CHECK(Print(Node()) == "");
}

TEST_CASE("Conditions side by side are ANDed, in one node however many there are") {
	Node node = Read("UNI ETH SOCK>2");
	CHECK(node.kind == Node::And);
	REQUIRE(node.children.size() == 3);
	CHECK(node.children[0] == Node("UNI"));
	CHECK(node.children[2] == Node("SOCK>2"));
	CHECK(Read("UNI AND ETH && SOCK>2") == node);
}

TEST_CASE("AND and OR bind equally and group from the left") {
	CHECK(Read("A OR B C") == Both(Node::And, Both(Node::Or, Node("A"), Node("B")), Node("C")));
	CHECK(Read("A B OR C") == Both(Node::Or, Both(Node::And, Node("A"), Node("B")), Node("C")));
	CHECK(Read("A || B") == Both(Node::Or, Node("A"), Node("B")));
}

TEST_CASE("Brackets group, and are kept where they were written") {
	Node grouped = Both(Node::And, Node("A"), Both(Node::And, Node("B"), Node("C")));
	CHECK(Read("A (B C)") == grouped);
	CHECK(Read("A ( B C )") == grouped);
	CHECK(Read("(A B) C") == Both(Node::And, Both(Node::And, Node("A"), Node("B")), Node("C")));
	CHECK(Read("(A)") == Node("A"));
}

TEST_CASE("A negation takes only what follows it") {
	CHECK(Read("!A B") == Both(Node::And, Negated(Node("A")), Node("B")));
	CHECK(Read("!(A OR B)") == Negated(Both(Node::Or, Node("A"), Node("B"))));
	CHECK(Read("A !B") == Both(Node::And, Node("A"), Negated(Node("B"))));
	CHECK(Read("!!A") == Negated(Negated(Node("A"))));
}

TEST_CASE("A leaf is kept as it was written") {
	Node node = Read("COUNT>1,FRES>30,LRES>30|ETH (MULTI107,36>2)");
	std::vector<std::string> leaves = Leaves(node);
	REQUIRE(leaves.size() == 2);
	CHECK(leaves[0] == "COUNT>1,FRES>30,LRES>30|ETH");
	CHECK(leaves[1] == "MULTI107,36>2");
}

TEST_CASE("A tree is written as text that reads back as the same tree") {
	const char* conditions[] = {
		"UNI", "UNI ETH", "A OR B", "A OR B C", "A B OR C", "A (B C)", "(A B) C",
		"!A", "!(A B)", "!!A", "A !(B OR !C) D",
		"(NORM OR EXC OR ELT OR rin OR amu) NMAG !RW",
		"!CLASSIC (tow OR gts OR xit OR upk OR ush) !ETH MAG SOCK=3 FBR>29",
	};
	for (const char* condition : conditions) {
		Node node = Read(condition);
		std::string written = Print(node);
		INFO("condition: " << condition << " written: " << written);
		CHECK(Read(written) == node);
	}

	CHECK(Print(Read("A AND B OR C")) == "(A B) OR C");
	CHECK(Print(Read("!( A || B )")) == "!(A OR B)");
}

TEST_CASE("What is not a whole condition is said, in words") {
	CHECK(Problem("(A B") == "A bracket is opened and never closed");
	CHECK(Problem("A B)") == "A bracket is closed that was never opened");
	CHECK(Problem("A OR") == "Nothing follows OR");
	CHECK(Problem("AND A") == "Nothing comes before AND");
	CHECK(Problem("A !") == "Nothing follows !");
	CHECK(Problem("A ()") == "A pair of brackets has nothing in it");

	Node node = Node("left over");
	CHECK_FALSE(Parse("(A", node));
	CHECK(node == Node());
}

TEST_CASE("Every shipped condition is judged the same once read and written back") {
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

		Node node;
		std::string error;
		INFO("condition: " << condition);
		REQUIRE(Parse(condition, node, &error));
		std::string written = Print(node);
		INFO("written: " << written);

		Node again;
		REQUIRE(Parse(written, again));
		CHECK(again == node);
		CHECK(Judged(written) == Judged(condition));
		read++;
	}
	// The shipped filter has thousands of rules. Reading a handful would mean
	// the lines were not found, and nothing above was checked.
	CHECK(read > 3000);
}
