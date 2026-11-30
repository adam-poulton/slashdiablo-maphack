#include "ConditionRows.h"
#include <cctype>
#include <cstdlib>
#include <sstream>
#include <vector>
#include "ConditionTree.h"

using ConditionTree::Node;

namespace ConditionRows {
	namespace {
		struct QualityName {
			const char* word;		// as the filter writes it, empty for any
			const char* label;
		};

		const QualityName Qualities[QualityCount] = {
			{ "", "Any" },
			{ "NMAG", "Not magical" },
			{ "MAG", "Magic" },
			{ "RARE", "Rare" },
			{ "SET", "Set" },
			{ "UNI", "Unique" },
			{ "CRAFT", "Crafted" },
		};

		const char* const EtherealLabels[EtherealCount] = {
			"Either", "Ethereal", "Not ethereal"
		};

		const char* const EtherealWord = "ETH";
		const char* const SocketsWord = "SOCK";
		const char* const LevelWord = "ILVL";

		// The filter's words for a kind of item. The numbered ones, such as EQ1
		// and WP10, are told by how they start.
		const ItemKind Kinds[] = {
			{ "ARMOR", "Any armor" },
			{ "HELM", "Helms" },
			{ "CHEST", "Body armor" },
			{ "SHIELD", "Shields" },
			{ "GLOVES", "Gloves" },
			{ "BOOTS", "Boots" },
			{ "BELT", "Belts" },
			{ "CIRC", "Circlets" },
			{ "DRU", "Druid pelts" },
			{ "BAR", "Barbarian helms" },
			{ "DIN", "Paladin shields" },
			{ "NEC", "Necromancer heads" },
			{ "SIN", "Assassin claws" },
			{ "SOR", "Sorceress orbs" },
			{ "ZON", "Amazon weapons" },
			{ "WEAPON", "Any weapon" },
			{ "AXE", "Axes" },
			{ "MACE", "Maces" },
			{ "SWORD", "Swords" },
			{ "DAGGER", "Daggers" },
			{ "THROWING", "Throwing weapons" },
			{ "JAV", "Javelins" },
			{ "SPEAR", "Spears" },
			{ "POLEARM", "Polearms" },
			{ "BOW", "Bows" },
			{ "XBOW", "Crossbows" },
			{ "STAFF", "Staves" },
			{ "WAND", "Wands" },
			{ "SCEPTER", "Scepters" },
		};

		bool AllDigits(const std::string& text) {
			if (text.empty())
				return false;
			for (char c : text)
				if (!std::isdigit((unsigned char)c))
					return false;
			return true;
		}

		bool IsLeaf(const Node& node, const char* word) {
			return node.kind == Node::Leaf && node.text == word;
		}

		// A comparison of the word against a number, as a bound on a range. False
		// where the node is not one, or the bound it gives is already taken.
		bool TakeBound(const Node& node, const char* word, int& min, int& max) {
			if (node.kind != Node::Leaf)
				return false;
			size_t length = std::string(word).length();
			if (node.text.compare(0, length, word) != 0 || node.text.length() < length + 2)
				return false;
			char op = node.text[length];
			std::string digits = node.text.substr(length + 1);
			if (!AllDigits(digits) || digits.length() > 6)
				return false;
			int value = std::atoi(digits.c_str());

			switch (op) {
			case '>':
				if (min != NoBound)
					return false;
				min = value + 1;
				return true;
			case '<':
				if (max != NoBound || value == 0)
					return false;
				max = value - 1;
				return true;
			case '=':
				if (min != NoBound || max != NoBound)
					return false;
				min = max = value;
				return true;
			default:
				return false;
			}
		}

		// One item word, or several any of which will do.
		bool TakeItems(const Node& node, std::string& items) {
			if (node.kind == Node::Leaf) {
				if (!IsItemWord(node.text))
					return false;
				items = node.text;
				return true;
			}
			if (node.kind != Node::Or || node.children.empty())
				return false;
			std::string words;
			for (const Node& child : node.children) {
				if (child.kind != Node::Leaf || !IsItemWord(child.text))
					return false;
				words += (words.empty() ? "" : " ") + child.text;
			}
			items = words;
			return true;
		}

		void WriteBounds(const char* word, int min, int max, std::vector<std::string>& parts) {
			if (min != NoBound && min == max) {
				parts.push_back(std::string(word) + "=" + std::to_string(min));
				return;
			}
			if (min > 0)
				parts.push_back(std::string(word) + ">" + std::to_string(min - 1));
			if (max != NoBound)
				parts.push_back(std::string(word) + "<" + std::to_string(max + 1));
		}
	}

	const std::vector<ItemKind>& ItemKinds() {
		static const std::vector<ItemKind> kinds(Kinds, Kinds + sizeof(Kinds) / sizeof(Kinds[0]));
		return kinds;
	}

	bool IsItemWord(const std::string& word) {
		// A code is three characters with no capital among them, which is how
		// the filter itself tells one.
		if (word.length() == 3) {
			bool capital = false;
			for (char c : word)
				if (std::isupper((unsigned char)c))
					capital = true;
			if (!capital)
				return true;
		}
		for (const ItemKind& kind : ItemKinds())
			if (word == kind.word)
				return true;
		const char* const numbered[] = { "EQ", "CL", "WP" };
		for (const char* start : numbered)
			if (word.compare(0, 2, start) == 0 && AllDigits(word.substr(2)))
				return true;
		return false;
	}

	Rows Read(const std::string& condition) {
		Rows rows;
		Node root;
		if (!ConditionTree::Parse(condition, root)) {
			rows.more = condition;
			return rows;
		}

		// Whatever is asked at the top, each of which has to hold.
		std::vector<Node> asked;
		if (root.kind == Node::And)
			asked = root.children;
		else
			asked.push_back(root);

		std::vector<Node> rest;
		bool haveQuality = false, haveEthereal = false, haveItems = false;
		for (const Node& node : asked) {
			if (!haveQuality && node.kind == Node::Leaf) {
				bool taken = false;
				for (unsigned int quality = NonMagic; quality < QualityCount; quality++) {
					if (node.text == Qualities[quality].word) {
						rows.quality = quality;
						haveQuality = taken = true;
						break;
					}
				}
				if (taken)
					continue;
			}
			if (!haveEthereal && IsLeaf(node, EtherealWord)) {
				rows.ethereal = IsEthereal;
				haveEthereal = true;
				continue;
			}
			if (!haveEthereal && node.kind == Node::Not && node.children.size() == 1 &&
					IsLeaf(node.children[0], EtherealWord)) {
				rows.ethereal = NotEthereal;
				haveEthereal = true;
				continue;
			}
			if (TakeBound(node, SocketsWord, rows.minSockets, rows.maxSockets))
				continue;
			if (TakeBound(node, LevelWord, rows.minLevel, rows.maxLevel))
				continue;
			if (!haveItems && TakeItems(node, rows.items)) {
				haveItems = true;
				continue;
			}
			rest.push_back(node);
		}

		if (rest.size() == 1)
			rows.more = ConditionTree::Print(rest[0]);
		else if (!rest.empty())
			rows.more = ConditionTree::Print(Node(Node::And, rest));
		return rows;
	}

	std::string Write(const Rows& rows) {
		std::vector<std::string> parts;

		std::vector<std::string> items;
		std::stringstream words(rows.items);
		std::string word;
		while (words >> word)
			items.push_back(word);
		if (items.size() == 1) {
			parts.push_back(items[0]);
		} else if (!items.empty()) {
			std::string any = "(";
			for (size_t i = 0; i < items.size(); i++)
				any += (i ? " OR " : "") + items[i];
			parts.push_back(any + ")");
		}

		if (rows.quality > AnyQuality && rows.quality < QualityCount)
			parts.push_back(Qualities[rows.quality].word);
		if (rows.ethereal == IsEthereal)
			parts.push_back(EtherealWord);
		else if (rows.ethereal == NotEthereal)
			parts.push_back(std::string("!") + EtherealWord);
		WriteBounds(SocketsWord, rows.minSockets, rows.maxSockets, parts);
		WriteBounds(LevelWord, rows.minLevel, rows.maxLevel, parts);

		// What else is asked is asked as well, so anything in it that would take
		// in what is written ahead of it is bracketed off.
		Node more;
		bool read = ConditionTree::Parse(rows.more, more);
		if (!read) {
			parts.push_back(rows.more);
		} else if (more.kind == Node::Or && !parts.empty()) {
			parts.push_back("(" + ConditionTree::Print(more) + ")");
		} else if (more.kind != Node::And || !more.children.empty()) {
			parts.push_back(ConditionTree::Print(more));
		}

		std::string condition;
		for (size_t i = 0; i < parts.size(); i++)
			condition += (i ? " " : "") + parts[i];
		return condition;
	}

	const char* QualityLabel(unsigned int quality) {
		return quality < QualityCount ? Qualities[quality].label : "";
	}

	const char* EtherealLabel(unsigned int ethereal) {
		return ethereal < EtherealCount ? EtherealLabels[ethereal] : "";
	}
}
