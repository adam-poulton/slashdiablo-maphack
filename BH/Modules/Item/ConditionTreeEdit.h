#pragma once
#include <string>
#include <vector>
#include "ConditionTree.h"

/*
 * A condition's tree as something to be edited a node at a time.
 *
 * A tree builder shows a condition as rows, one to a node, each set in under
 * the node it belongs to, and changes it by acting on the row in hand: adding
 * a condition inside a group or after a node, turning a node into its opposite,
 * taking one out. Those are here, apart from whatever draws the rows.
 *
 * The tree being edited always has a group of everything at its top, so there
 * is always somewhere to add to, and it is allowed to hold what a condition
 * cannot: a condition with nothing written in it yet, a group with nothing in
 * it. Written() leaves those out.
 */
namespace ConditionTree {
	// Where a node is: which child to take at each step down from the top. The
	// top itself is the empty path.
	typedef std::vector<unsigned int> Path;

	struct Row {
		Path path;
		unsigned int depth;		// how far in it is set
		Node::Kind kind;
		std::string label;		// a condition as written, or what a group asks of what is in it
	};

	// A condition read for editing: its tree, under a group of everything where
	// it is not one already. False for text that is not a whole condition,
	// leaving a tree of nothing.
	bool ReadForEdit(const std::string& text, Node& root, std::string* error = NULL);

	// The tree as rows, the top first and each node ahead of what is in it.
	std::vector<Row> Rows(const Node& root);

	// The node at a path, or NULL where the path leads nowhere.
	Node* At(Node& root, const Path& path);

	// Each of these answers the path of the node that should be in hand
	// afterwards, and changes nothing where the path leads nowhere.
	//
	// Adds a node as the last thing in a group. On a condition, or on a node's
	// opposite, it is added after it.
	Path AddInside(Node& root, const Path& at, const Node& added);

	// Adds a node as the next thing after another in the group that one is in.
	// On the top it is added inside.
	Path AddAfter(Node& root, const Path& at, const Node& added);

	// Takes a node out, with everything in it. Taking out what a Not holds takes
	// the Not with it. The top cannot be taken out.
	Path Remove(Node& root, const Path& at);

	// Turns a node into its opposite, or back. The top cannot be.
	Path ToggleNot(Node& root, const Path& at);

	// Makes a group ask for all of what is in it or for any of it, and turns a
	// condition into a group holding it. The top always asks for all.
	Path SetGroup(Node& root, const Path& at, Node::Kind kind);

	// The condition the tree amounts to, with whatever is still unwritten or
	// empty left out.
	std::string Written(const Node& root);

	// What a group's row says of what is in it.
	const char* GroupLabel(Node::Kind kind);
}
