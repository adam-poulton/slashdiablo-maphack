#pragma once
#include <string>
#include <vector>

/*
 * A filter condition as a tree, and as the text a filter line writes it in.
 *
 * The filter reads a condition straight into the order it is judged in and
 * keeps nothing that could be shown or written back. This reads the same text
 * into a shape that can be: what is edited as rows or as a nested tree is one
 * of these, and what is kept is the text Print() gives.
 *
 * It reads a condition the way the filter does, which is not the way most
 * things do. AND and OR bind equally and group from the left, so "A OR B C" is
 * A or B, and also C. A negation takes only what follows it. Two things written
 * side by side are ANDed.
 *
 * What a condition asks about an item is not looked at: a leaf is a token kept
 * as it was written, for the filter to make sense of. So this depends on
 * nothing, and can be built and tested without the filter.
 */
namespace ConditionTree {
	struct Node {
		enum Kind {
			Leaf,	// one condition, as text
			Not,	// one child
			And,	// every child, of which there may be none: no condition at all
			Or		// any child
		};

		Kind kind;
		std::string text;			// a leaf's token
		std::vector<Node> children;

		Node() : kind(And) {}
		explicit Node(const std::string& token) : kind(Leaf), text(token) {}
		Node(Kind kind, std::vector<Node> children) : kind(kind), children(children) {}

		bool operator==(const Node& other) const {
			return kind == other.kind && text == other.text && children == other.children;
		}
		bool operator!=(const Node& other) const { return !(*this == other); }
	};

	// Reads a condition. Text of nothing but spaces is no condition, which is an
	// And with no children.
	//
	// Answers false for text that is not a whole condition, such as a bracket
	// left open or an OR with nothing after it, leaving the node as no condition;
	// error then says what is wrong, in words for whoever typed it.
	bool Parse(const std::string& text, Node& root, std::string* error = NULL);

	// The text a tree is written as. AND is written as a space, and anything
	// grouped is bracketed, whether or not reading it back would need the
	// brackets. A tree Parse() gave is read back from its text as the same tree.
	// A tree put together by hand is too, so long as every And and Or under the
	// root has two children or more.
	std::string Print(const Node& root);

	// The tree's leaves, in the order they are written.
	std::vector<std::string> Leaves(const Node& root);
}
