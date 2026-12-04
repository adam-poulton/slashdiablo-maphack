#include "ConditionBuilder.h"
#include "ConditionTree.h"

using ConditionRows::NoBound;
using ConditionRows::Rows;

namespace ConditionBuilder {
	namespace {
		struct Described {
			const char* label;
			Shape shape;
		};

		const Described Kinds[KindCount] = {
			{ "Items", Names },
			{ "Not items", Names },
			{ "Quality", OneOf },
			{ "Grade", Grades },
			{ "Make", OneOf },
			{ "Ethereal", OneOf },
			{ "Identified", OneOf },
			{ "Runeword", OneOf },
			{ "Fool's mod", OneOf },
			{ "Sockets", Range },
			{ "Item level", Range },
			{ "Rune", Steps },
			{ "Gem grade", Steps },
			{ "Gem type", OneOf },
			{ "Stat", Number },
			{ "Game", OneOf },
			{ "Char class", OneOf },
			{ "Filter level", Range },
			{ "Char level", Range },
			{ "Difficulty", OneOf },
			{ "Written", Text },
		};

		// The row of a term's kind that a OneOf sets. Every one of them counts
		// from 1, with 0 for not asked.
		unsigned int* Choice(Rows& rows, Kind kind) {
			switch (kind) {
			case Quality: return &rows.quality;
			case Make: return &rows.make;
			case Ethereal: return &rows.ethereal;
			case Identified: return &rows.identified;
			case Runeword: return &rows.runeword;
			case Fools: return &rows.fools;
			case GemType: return &rows.gemType;
			case GameType: return &rows.gameType;
			case CharClass: return &rows.charClass;
			case Difficulty: return &rows.difficulty;
			default: return NULL;
			}
		}

		bool EndsOf(Rows& rows, Kind kind, int*& min, int*& max) {
			switch (kind) {
			case Sockets: min = &rows.minSockets; max = &rows.maxSockets; return true;
			case ItemLevel: min = &rows.minLevel; max = &rows.maxLevel; return true;
			case Rune: min = &rows.minRune; max = &rows.maxRune; return true;
			case GemGrade: min = &rows.minGem; max = &rows.maxGem; return true;
			case FilterLevel: min = &rows.minFilter; max = &rows.maxFilter; return true;
			case CharLevel: min = &rows.minChar; max = &rows.maxChar; return true;
			default: return false;
			}
		}

		// The one kind whose row the rows set, where they set exactly one.
		bool Single(Rows rows, Kind& kind) {
			std::vector<Kind> set;
			if (!rows.items.empty())
				set.push_back(Items);
			if (!rows.notItems.empty())
				set.push_back(NotItems);
			if (rows.grades != 0)
				set.push_back(Grade);
			for (size_t i = 0; i < rows.stats.size(); i++)
				set.push_back(Stat);
			if (!rows.more.empty())
				set.push_back(Written);
			for (int each = 0; each < KindCount; each++) {
				unsigned int* choice = Choice(rows, (Kind)each);
				int* min = NULL;
				int* max = NULL;
				if (choice && *choice != 0)
					set.push_back((Kind)each);
				else if (EndsOf(rows, (Kind)each, min, max) && (*min != NoBound || *max != NoBound))
					set.push_back((Kind)each);
			}
			if (set.size() != 1)
				return false;
			kind = set[0];
			return true;
		}

		Node TermOf(Kind kind, const Rows& rows) {
			Node term;
			term.type = Node::Term;
			term.kind = kind;
			term.asks = rows;
			return term;
		}

		// In a list of everything, the two ends of one range are one term, and
		// the items it must not be are one term, wherever among the rest each
		// was written.
		void Gather(std::vector<Node>& terms) {
			for (size_t i = 0; i < terms.size(); i++) {
				if (terms[i].type != Node::Term)
					continue;
				for (size_t j = i + 1; j < terms.size(); ) {
					Node& into = terms[i];
					Node& from = terms[j];
					bool taken = false;
					if (from.type == Node::Term && from.kind == into.kind) {
						int* min = NULL;
						int* max = NULL;
						int* fromMin = NULL;
						int* fromMax = NULL;
						if (into.kind == NotItems) {
							into.asks.notItems += " " + from.asks.notItems;
							taken = true;
						} else if (EndsOf(into.asks, into.kind, min, max) &&
								EndsOf(from.asks, from.kind, fromMin, fromMax)) {
							if (*max == NoBound && *fromMin == NoBound) {
								*max = *fromMax;
								taken = true;
							} else if (*min == NoBound && *fromMax == NoBound) {
								*min = *fromMin;
								taken = true;
							}
						}
					}
					if (taken)
						terms.erase(terms.begin() + j);
					else
						j++;
				}
			}
		}

		Node FromTree(const ConditionTree::Node& node) {
			typedef ConditionTree::Node Tree;
			std::string text = ConditionTree::Print(node);
			Rows rows = ConditionRows::Read(text);
			Kind kind;
			if (Single(rows, kind) && kind != Written)
				return TermOf(kind, rows);

			if (node.kind == Tree::And || node.kind == Tree::Or) {
				Node list = NewList(node.kind == Tree::And ? Node::All : Node::Any);
				for (const Tree& child : node.children)
					list.children.push_back(FromTree(child));
				if (list.type == Node::All)
					Gather(list.children);
				return list;
			}

			Rows written;
			written.more = text;
			return TermOf(Written, written);
		}

		Node::Type Other(Node::Type type) {
			return type == Node::All ? Node::Any : Node::All;
		}

		// Puts what a list holds where the list was.
		void Spill(Node& parent, unsigned int step) {
			std::vector<Node> held = parent.children[step].children;
			parent.children.erase(parent.children.begin() + step);
			parent.children.insert(parent.children.begin() + step, held.begin(), held.end());
		}

		// Lays what a list holds and then its foot. joined and joins are how its
		// first row joins what is over the list, and opens how many boxes start
		// with that row.
		void LayList(const Node& list, const Path& at, unsigned int depth, unsigned int opens,
				bool joined, const Path& joins, std::vector<Place>& places) {
			Place place;
			place.depth = depth;
			for (unsigned int i = 0; i < list.children.size(); i++) {
				const Node& child = list.children[i];
				place.at = at;
				place.at.push_back(i);
				place.opens = i == 0 ? opens : 0;
				place.joined = i == 0 ? joined : true;
				place.joins = i == 0 ? joins : at;
				if (child.type == Node::Term)
					places.push_back(place);
				else
					LayList(child, place.at, depth + 1, place.opens + 1, place.joined, place.joins, places);
			}
			Place foot;
			foot.at = at;
			foot.foot = true;
			foot.depth = depth;
			foot.opens = list.children.empty() ? opens : 0;
			places.push_back(foot);
		}

		// False for a node that asks nothing.
		bool ToTree(const Node& node, ConditionTree::Node& tree) {
			typedef ConditionTree::Node Tree;
			if (node.type == Node::Term) {
				std::string text = ConditionRows::Write(node.asks);
				if (text.find_first_not_of(" \t") == std::string::npos)
					return false;
				// Text that cannot be read is kept, so that what is wrong with
				// it is said of the condition it is part of.
				if (!ConditionTree::Parse(text, tree))
					tree = Tree(text);
				return true;
			}

			Tree::Kind kind = node.type == Node::All ? Tree::And : Tree::Or;
			std::vector<Tree> asked;
			for (const Node& child : node.children) {
				Tree each;
				if (!ToTree(child, each))
					continue;
				// The two ends of a range are asked beside the rest of a list of
				// everything, and need no brackets of their own.
				if (child.type == Node::Term && each.kind == Tree::And && kind == Tree::And)
					asked.insert(asked.end(), each.children.begin(), each.children.end());
				else
					asked.push_back(each);
			}
			if (asked.empty())
				return false;
			tree = asked.size() == 1 ? asked[0] : Tree(kind, asked);
			return true;
		}
	}

	const char* KindLabel(Kind kind) {
		return kind < KindCount ? Kinds[kind].label : "";
	}

	Shape ShapeOf(Kind kind) {
		return kind < KindCount ? Kinds[kind].shape : Text;
	}

	Node NewTerm(Kind kind) {
		Node term = TermOf(kind, Rows());
		if (unsigned int* choice = Choice(term.asks, kind))
			*choice = 1;
		return term;
	}

	Node NewList(Node::Type type) {
		Node list;
		list.type = type == Node::Any ? Node::Any : Node::All;
		return list;
	}

	bool Says(const Node& term) {
		return term.type == Node::Term && !ConditionRows::Write(term.asks).empty();
	}

	std::vector<std::string> Options(Kind kind) {
		std::vector<std::string> options;
		switch (kind) {
		case Quality:
			for (unsigned int i = 1; i < ConditionRows::QualityCount; i++)
				options.push_back(ConditionRows::QualityLabel(i));
			break;
		case Make:
			for (unsigned int i = 1; i < ConditionRows::MakeCount; i++)
				options.push_back(ConditionRows::MakeLabel(i));
			break;
		case Ethereal:
		case Identified:
		case Runeword:
		case Fools:
			options.push_back("Yes");
			options.push_back("No");
			break;
		case GemType:
			for (unsigned int i = 1; i <= ConditionRows::GemTypes; i++)
				options.push_back(ConditionRows::GemTypeLabel(i));
			break;
		case GameType:
			for (unsigned int i = 1; i < ConditionRows::GameTypeCount; i++)
				options.push_back(ConditionRows::GameTypeLabel(i));
			break;
		case CharClass:
			for (unsigned int i = 1; i <= ConditionRows::CharClassChoices; i++)
				options.push_back(ConditionRows::CharClassLabel(i));
			break;
		case Difficulty:
			for (unsigned int i = 1; i <= ConditionRows::Difficulties; i++)
				options.push_back(ConditionRows::DifficultyLabel(i));
			break;
		default:
			break;
		}
		return options;
	}

	unsigned int Chosen(const Node& term) {
		Rows rows = term.asks;
		unsigned int* choice = Choice(rows, term.kind);
		return choice && *choice > 0 ? *choice - 1 : 0;
	}

	void Choose(Node& term, unsigned int option) {
		if (unsigned int* choice = Choice(term.asks, term.kind))
			*choice = option + 1;
	}

	bool Ends(Node& term, int*& min, int*& max) {
		return term.type == Node::Term && EndsOf(term.asks, term.kind, min, max);
	}

	std::vector<std::string> StepLabels(Kind kind) {
		std::vector<std::string> labels;
		if (kind == Rune)
			for (unsigned int i = 0; i <= ConditionRows::Runes; i++)
				labels.push_back(ConditionRows::RuneLabel(i));
		else if (kind == GemGrade)
			for (unsigned int i = 0; i <= ConditionRows::GemGrades; i++)
				labels.push_back(ConditionRows::GemGradeLabel(i));
		return labels;
	}

	unsigned int Digits(Kind kind) {
		return kind == Sockets || kind == FilterLevel ? 1 : 2;
	}

	std::string& Words(Node& term) {
		return term.kind == NotItems ? term.asks.notItems : term.asks.items;
	}

	Node Read(const std::string& condition) {
		ConditionTree::Node tree;
		Node top = NewList(Node::All);
		if (!ConditionTree::Parse(condition, tree)) {
			Rows rows;
			rows.more = condition;
			top.children.push_back(TermOf(Written, rows));
			return top;
		}
		if (tree.kind == ConditionTree::Node::And && tree.children.empty())
			return top;

		Node read = FromTree(tree);
		if (read.type == Node::All)
			return read;
		top.children.push_back(read);
		return top;
	}

	std::string Write(const Node& root) {
		ConditionTree::Node tree;
		return ToTree(root, tree) ? ConditionTree::Print(tree) : std::string();
	}

	Node* At(Node& root, const Path& path) {
		Node* node = &root;
		for (unsigned int step : path) {
			if (step >= node->children.size())
				return NULL;
			node = &node->children[step];
		}
		return node;
	}

	bool Find(const Node& root, unsigned int tag, Path& at) {
		if (root.tag == tag) {
			at.clear();
			return true;
		}
		for (unsigned int i = 0; i < root.children.size(); i++) {
			if (Find(root.children[i], tag, at)) {
				at.insert(at.begin(), i);
				return true;
			}
		}
		return false;
	}

	Path Add(Node& root, const Path& list, const Node& added) {
		Node* into = At(root, list);
		if (!into || into->type == Node::Term)
			return list;
		into->children.push_back(added);
		Path path = list;
		path.push_back((unsigned int)into->children.size() - 1);
		return path;
	}

	Path Split(Node& root, const Path& at, const Node& added) {
		if (at.empty() || !At(root, at))
			return at;
		const Node* parent = At(root, Path(at.begin(), at.end() - 1));
		Node list = NewList(Other(parent->type));
		Node* node = At(root, at);
		list.children.push_back(*node);
		list.children.push_back(added);
		*node = list;
		Path path = at;
		path.push_back(1);
		return path;
	}

	void Remove(Node& root, const Path& at) {
		if (at.empty() || !At(root, at))
			return;
		Path in(at.begin(), at.end() - 1);
		Node* parent = At(root, in);
		parent->children.erase(parent->children.begin() + at.back());
		if (in.empty() || parent->children.size() > 1)
			return;
		if (parent->children.empty()) {
			Remove(root, in);
			return;
		}

		Node left = parent->children[0];
		*parent = left;
		// A list that comes up into one of its own type is more of the same.
		Node* over = At(root, Path(in.begin(), in.end() - 1));
		if (left.type == over->type)
			Spill(*over, in.back());
	}

	void Flip(Node& root, const Path& list) {
		Node* node = At(root, list);
		if (!node || node->type == Node::Term)
			return;
		if (list.empty()) {
			Node either = NewList(Other(root.type));
			either.children.swap(root.children);
			root.children.push_back(either);
			return;
		}
		node->type = Other(node->type);
		if (list.size() == 1 && root.children.size() == 1 && node->type == root.type)
			Spill(root, 0);
	}

	std::vector<Place> Lay(const Node& root) {
		std::vector<Place> places;
		LayList(root, Path(), 0, 0, false, Path(), places);
		return places;
	}
}
