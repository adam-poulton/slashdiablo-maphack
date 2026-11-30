#include "doctest.h"
#include <string>
#include <vector>
#include "ConditionTreeEdit.h"

/*
 * A condition's tree edited a node at a time, as a tree builder edits it.
 */

using namespace ConditionTree;

namespace {

Node Editing(const std::string& text) {
	Node root;
	REQUIRE(ReadForEdit(text, root));
	return root;
}

Path PathOf(std::initializer_list<unsigned int> steps) {
	return Path(steps);
}

// The rows as their labels, each set in by a dot for every step down.
std::vector<std::string> Shown(const Node& root) {
	std::vector<std::string> shown;
	for (const Row& row : Rows(root))
		shown.push_back(std::string(row.depth, '.') + row.label);
	return shown;
}

}  // namespace

TEST_CASE("A condition is edited under a group of everything") {
	CHECK(Shown(Editing("")) == std::vector<std::string>({ "All of" }));
	CHECK(Shown(Editing("UNI")) == std::vector<std::string>({ "All of", ".UNI" }));
	CHECK(Shown(Editing("UNI rin")) == std::vector<std::string>({ "All of", ".UNI", ".rin" }));
	// One that asks for any of several is one thing under the top.
	CHECK(Shown(Editing("rin OR amu")) ==
		std::vector<std::string>({ "All of", ".Any of", "..rin", "..amu" }));
	CHECK(Shown(Editing("UNI !(rin OR amu)")) ==
		std::vector<std::string>({ "All of", ".UNI", ".Not", "..Any of", "...rin", "...amu" }));

	Node root = Node("left over");
	CHECK_FALSE(ReadForEdit("(UNI", root));
	CHECK(Shown(root) == std::vector<std::string>({ "All of" }));
}

TEST_CASE("What is written is the condition, whatever it was edited under") {
	const char* conditions[] = { "", "UNI", "UNI rin", "rin OR amu", "UNI !(rin OR amu)",
		"(NORM OR EXC OR ELT OR rin OR amu) NMAG !RW" };
	for (const char* condition : conditions) {
		Node read;
		REQUIRE(Parse(condition, read));
		CHECK(Written(Editing(condition)) == Print(read));
	}
}

TEST_CASE("A condition is added inside a group, or after a node") {
	Node root = Editing("UNI (rin OR amu)");

	Path added = AddInside(root, PathOf({ 1 }), Node("jew"));
	CHECK(added == PathOf({ 1, 2 }));
	CHECK(Written(root) == "UNI (rin OR amu OR jew)");

	added = AddAfter(root, PathOf({ 0 }), Node("ETH"));
	CHECK(added == PathOf({ 1 }));
	CHECK(Written(root) == "UNI ETH (rin OR amu OR jew)");

	// Inside a condition is after it, and after the top is inside it.
	added = AddInside(root, PathOf({ 0 }), Node("SOCK>2"));
	CHECK(added == PathOf({ 1 }));
	added = AddAfter(root, Path(), Node("ILVL>80"));
	CHECK(added == PathOf({ 4 }));
	CHECK(Written(root) == "UNI SOCK>2 ETH (rin OR amu OR jew) ILVL>80");

	CHECK(AddInside(root, PathOf({ 9 }), Node("x")) == PathOf({ 9 }));
	CHECK(Written(root) == "UNI SOCK>2 ETH (rin OR amu OR jew) ILVL>80");
}

TEST_CASE("What is not written yet is not part of the condition") {
	Node root = Editing("UNI");
	Path added = AddAfter(root, PathOf({ 0 }), Node(""));
	CHECK(Shown(root) == std::vector<std::string>({ "All of", ".UNI", "." }));
	CHECK(Written(root) == "UNI");

	At(root, added)->text = "rin";
	CHECK(Written(root) == "UNI rin");

	// Nor is a group with nothing in it, nor the opposite of nothing.
	added = AddAfter(root, added, Node(Node::Or, std::vector<Node>()));
	CHECK(Written(root) == "UNI rin");
	added = AddInside(root, added, Node(""));
	ToggleNot(root, added);
	CHECK(Written(root) == "UNI rin");
}

TEST_CASE("A node is turned into its opposite and back") {
	Node root = Editing("UNI ETH");
	Path at = ToggleNot(root, PathOf({ 1 }));
	CHECK(at == PathOf({ 1, 0 }));
	CHECK(Written(root) == "UNI !ETH");

	// From the condition under the Not, or from the Not itself.
	at = ToggleNot(root, at);
	CHECK(at == PathOf({ 1 }));
	CHECK(Written(root) == "UNI ETH");
	ToggleNot(root, PathOf({ 1 }));
	at = ToggleNot(root, PathOf({ 1 }));
	CHECK(at == PathOf({ 1 }));
	CHECK(Written(root) == "UNI ETH");

	CHECK(ToggleNot(root, Path()).empty());
	CHECK(Written(root) == "UNI ETH");
}

TEST_CASE("A node is taken out with everything in it") {
	Node root = Editing("UNI (rin OR amu) !ETH");

	// What a Not holds goes with the Not.
	Path at = Remove(root, PathOf({ 2, 0 }));
	CHECK(at == PathOf({ 1 }));
	CHECK(Written(root) == "UNI (rin OR amu)");

	at = Remove(root, PathOf({ 1, 0 }));
	CHECK(at == PathOf({ 1, 0 }));
	CHECK(Written(root) == "UNI amu");

	at = Remove(root, PathOf({ 1 }));
	CHECK(at == PathOf({ 0 }));
	at = Remove(root, PathOf({ 0 }));
	CHECK(at.empty());
	CHECK(Written(root) == "");

	CHECK(Remove(root, Path()).empty());
	CHECK(Shown(root) == std::vector<std::string>({ "All of" }));
}

TEST_CASE("A group asks for all or for any, and a condition can be made a group") {
	Node root = Editing("UNI (rin OR amu)");
	SetGroup(root, PathOf({ 1 }), Node::And);
	CHECK(Written(root) == "UNI (rin amu)");

	Path at = SetGroup(root, PathOf({ 0 }), Node::Or);
	CHECK(at == PathOf({ 0 }));
	AddInside(root, at, Node("SET"));
	CHECK(Written(root) == "(UNI OR SET) (rin amu)");

	// The top always asks for all.
	SetGroup(root, Path(), Node::Or);
	CHECK(Written(root) == "(UNI OR SET) (rin amu)");
}

TEST_CASE("After what a Not holds is after the Not") {
	Node root = Editing("!ETH UNI");
	Path at = AddAfter(root, PathOf({ 0, 0 }), Node("rin"));
	CHECK(at == PathOf({ 1 }));
	CHECK(Written(root) == "!ETH rin UNI");
}
