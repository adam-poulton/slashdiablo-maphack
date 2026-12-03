#pragma once
#include <string>
#include <vector>
#include "ConditionRows.h"

/*
 * A condition as something built up a piece at a time.
 *
 * A builder shows a condition as a list of the things it asks, each one thing
 * of one kind: which items, of what quality, with how many sockets, that a stat
 * is at least some number. They are added one at a time, so the list holds only
 * what is asked. A list asks for all of what is in it or for any of it, and can
 * hold another list, so "rare, and either of these two stats" is a list of
 * everything with a list of anything in it.
 *
 * What one thing asks is held as the rows of a form with only its own row set,
 * so it is written and read by what writes and reads the rows, and means here
 * what it means there. A piece of a condition that no kind holds is kept as it
 * is written.
 */
namespace ConditionBuilder {
	// In the order they are offered in.
	enum Kind {
		Items,
		NotItems,
		Quality,
		Grade,
		Make,
		Ethereal,
		Identified,
		Runeword,
		Fools,
		Sockets,
		ItemLevel,
		Rune,
		GemGrade,
		GemType,
		Stat,
		GameType,
		CharClass,
		FilterLevel,
		CharLevel,
		Difficulty,
		Written,
		KindCount
	};

	// What a kind is set with.
	enum Shape {
		Names,		// items, picked by name
		OneOf,		// one of a few things
		Grades,		// any of the three grades
		Range,		// two numbers it lies between
		Steps,		// two named steps it lies between
		Number,		// a number asked of a stat
		Text		// as the filter writes it
	};

	struct Node {
		enum Type { All, Any, Term };

		Type type;
		Kind kind;						// a term's
		ConditionRows::Rows asks;		// a term's, with only its kind's row set
		std::vector<Node> children;		// a list's

		Node() : type(All), kind(Written) {}

		bool operator==(const Node& other) const {
			return type == other.type && children == other.children &&
				(type != Term || (kind == other.kind && asks == other.asks));
		}
		bool operator!=(const Node& other) const { return !(*this == other); }
	};

	// Where a node is: which child to take at each step down from the top.
	typedef std::vector<unsigned int> Path;

	const char* KindLabel(Kind kind);
	Shape ShapeOf(Kind kind);

	// A term of a kind as it is when added: asking the first of what its kind
	// chooses between, or nothing yet where there is something to fill in.
	Node NewTerm(Kind kind);
	Node NewList(Node::Type type);

	// Whether a term asks anything yet. One that does not is left out of the
	// condition.
	bool Says(const Node& term);

	// What a kind set with OneOf chooses between, and which of them a term has.
	std::vector<std::string> Options(Kind kind);
	unsigned int Chosen(const Node& term);
	void Choose(Node& term, unsigned int option);

	// The two ends of a kind set with Range or Steps, ConditionRows::NoBound
	// for none. False for any other kind.
	bool Ends(Node& term, int*& min, int*& max);

	// The steps a kind set with Steps runs through, from "Any" for no bound.
	std::vector<std::string> StepLabels(Kind kind);

	// The most digits either end of a kind set with Range has.
	unsigned int Digits(Kind kind);

	// The words of a term of items, with spaces between them.
	std::string& Words(Node& term);

	// A condition as a list at the top, which asks for everything unless the
	// condition is alternatives. Text that cannot be read is one term, as it is
	// written.
	Node Read(const std::string& condition);

	// The condition a tree amounts to, with terms that ask nothing yet and
	// lists holding nothing left out.
	std::string Write(const Node& root);

	// The node at a path, or NULL where the path leads nowhere.
	Node* At(Node& root, const Path& path);

	// Adds a node as the last thing in a list, and answers where it is. Changes
	// nothing where the path is not a list's.
	Path Add(Node& root, const Path& list, const Node& added);

	// Takes a node out, with everything in it. The top stays.
	void Remove(Node& root, const Path& at);
}
