#include "ConditionTreeEdit.h"

namespace ConditionTree {
	namespace {
		bool IsGroup(const Node& node) {
			return node.kind == Node::And || node.kind == Node::Or;
		}

		void Collect(const Node& node, Path& path, std::vector<Row>& rows) {
			Row row;
			row.path = path;
			row.depth = (unsigned int)path.size();
			row.kind = node.kind;
			row.label = node.kind == Node::Leaf ? node.text : GroupLabel(node.kind);
			rows.push_back(row);
			for (unsigned int i = 0; i < node.children.size(); i++) {
				path.push_back(i);
				Collect(node.children[i], path, rows);
				path.pop_back();
			}
		}

		Path Parent(const Path& path) {
			return Path(path.begin(), path.end() - 1);
		}

		// The node with what cannot be written taken out of it. False where
		// nothing of it is left.
		bool Tidied(const Node& node, Node& tidy) {
			if (node.kind == Node::Leaf) {
				tidy = node;
				return node.text.find_first_not_of(" \t") != std::string::npos;
			}
			std::vector<Node> kept;
			for (const Node& child : node.children) {
				Node tidyChild;
				if (Tidied(child, tidyChild))
					kept.push_back(tidyChild);
			}
			if (kept.empty())
				return false;
			// A group left holding one thing is that thing.
			if (IsGroup(node) && kept.size() == 1) {
				tidy = kept[0];
				return true;
			}
			tidy = Node(node.kind, kept);
			return true;
		}
	}

	const char* GroupLabel(Node::Kind kind) {
		switch (kind) {
		case Node::And: return "All of";
		case Node::Or: return "Any of";
		case Node::Not: return "Not";
		default: return "";
		}
	}

	bool ReadForEdit(const std::string& text, Node& root, std::string* error) {
		Node read;
		if (!Parse(text, read, error)) {
			root = Node();
			return false;
		}
		if (read.kind == Node::And) {
			root = read;
		} else {
			std::vector<Node> children;
			children.push_back(read);
			root = Node(Node::And, children);
		}
		return true;
	}

	std::vector<Row> Rows(const Node& root) {
		std::vector<Row> rows;
		Path path;
		Collect(root, path, rows);
		return rows;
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

	Path AddInside(Node& root, const Path& at, const Node& added) {
		Node* node = At(root, at);
		if (!node)
			return at;
		if (!IsGroup(*node))
			return AddAfter(root, at, added);
		node->children.push_back(added);
		Path path = at;
		path.push_back((unsigned int)node->children.size() - 1);
		return path;
	}

	Path AddAfter(Node& root, const Path& at, const Node& added) {
		if (!At(root, at))
			return at;
		if (at.empty())
			return AddInside(root, at, added);

		// What a Not holds has nothing after it: the new node goes after the Not.
		Path beside = at;
		Node* parent = At(root, Parent(beside));
		while (parent->kind == Node::Not && beside.size() > 1) {
			beside = Parent(beside);
			parent = At(root, Parent(beside));
		}
		if (parent->kind == Node::Not)
			return at;

		unsigned int place = beside.back() + 1;
		parent->children.insert(parent->children.begin() + place, added);
		Path path = Parent(beside);
		path.push_back(place);
		return path;
	}

	Path Remove(Node& root, const Path& at) {
		if (at.empty() || !At(root, at))
			return at;
		Path gone = at;
		Node* parent = At(root, Parent(gone));
		while (parent->kind == Node::Not && gone.size() > 1) {
			gone = Parent(gone);
			parent = At(root, Parent(gone));
		}
		unsigned int place = gone.back();
		parent->children.erase(parent->children.begin() + place);

		// What took its place, or what was before it, or the group it was in.
		Path path = Parent(gone);
		if (!parent->children.empty())
			path.push_back(place < parent->children.size() ? place :
				(unsigned int)parent->children.size() - 1);
		return path;
	}

	Path ToggleNot(Node& root, const Path& at) {
		Node* node = At(root, at);
		if (at.empty() || !node)
			return at;

		// A Not is undone, as is the Not around the node in hand.
		Node* parent = At(root, Parent(at));
		if (node->kind == Node::Not && !node->children.empty()) {
			Node inner = node->children[0];
			*node = inner;
			return at;
		}
		if (parent->kind == Node::Not) {
			Node inner = *node;
			*parent = inner;
			return Parent(at);
		}

		std::vector<Node> children;
		children.push_back(*node);
		*node = Node(Node::Not, children);
		Path path = at;
		path.push_back(0);
		return path;
	}

	Path SetGroup(Node& root, const Path& at, Node::Kind kind) {
		Node* node = At(root, at);
		if (at.empty() || !node || (kind != Node::And && kind != Node::Or))
			return at;
		if (IsGroup(*node)) {
			node->kind = kind;
			return at;
		}
		if (node->kind == Node::Not)
			return at;
		std::vector<Node> children;
		children.push_back(*node);
		*node = Node(kind, children);
		return at;
	}

	std::string Written(const Node& root) {
		Node tidy;
		if (!Tidied(root, tidy))
			return std::string();
		return Print(tidy);
	}
}
