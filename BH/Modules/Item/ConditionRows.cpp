#include "ConditionRows.h"
#include <algorithm>
#include <cctype>
#include <climits>
#include <cstdlib>
#include <sstream>
#include <vector>
#include "ConditionTree.h"

using ConditionTree::Node;

namespace ConditionRows {
	namespace {
		struct Named {
			const char* word;		// as the filter writes it, empty for not asked
			const char* label;
		};

		const Named Qualities[QualityCount] = {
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

		// A word and its opposite, which is the word with a ! ahead of it.
		const Named Makes[MakeCount] = {
			{ "", "Any" },
			{ "SUP", "Superior" },
			{ "!SUP", "Not superior" },
			{ "INF", "Inferior" },
			{ "!INF", "Not inferior" },
		};

		const Named CharClassNames[CharClassChoices + 1] = {
			{ "", "Any" },
			{ "AMAZON", "Amazon" },
			{ "SORCERESS", "Sorceress" },
			{ "NECROMANCER", "Necromancer" },
			{ "PALADIN", "Paladin" },
			{ "BARBARIAN", "Barbarian" },
			{ "DRUID", "Druid" },
			{ "ASSASSIN", "Assassin" },
			{ "!AMAZON", "Not Amazon" },
			{ "!SORCERESS", "Not Sorceress" },
			{ "!NECROMANCER", "Not Necromancer" },
			{ "!PALADIN", "Not Paladin" },
			{ "!BARBARIAN", "Not Barbarian" },
			{ "!DRUID", "Not Druid" },
			{ "!ASSASSIN", "Not Assassin" },
		};

		const char* const GameTypeLabels[GameTypeCount] = { "Either", "Expansion", "Classic" };
		const char* const RuneLabels[Runes + 1] = { "Any", "El", "Eld", "Tir", "Nef", "Eth",
			"Ith", "Tal", "Ral", "Ort", "Thul", "Amn", "Sol", "Shael", "Dol", "Hel", "Io", "Lum",
			"Ko", "Fal", "Lem", "Pul", "Um", "Mal", "Ist", "Gul", "Vex", "Ohm", "Lo", "Sur", "Ber",
			"Jah", "Cham", "Zod" };
		const char* const GemGradeLabels[GemGrades + 1] = { "Any", "Chipped", "Flawed",
			"Normal", "Flawless", "Perfect" };
		const char* const GemTypeLabels[GemTypes + 1] = { "Any", "Amethyst", "Diamond",
			"Emerald", "Ruby", "Sapphire", "Topaz", "Skull" };
		const char* const DifficultyLabels[Difficulties + 1] = { "Any", "Normal", "Nightmare",
			"Hell" };

		const char* const GradeWords[] = { "NORM", "EXC", "ELT" };

		const char* const EtherealWord = "ETH";
		const char* const IdentifiedWord = "ID";
		const char* const RunewordWord = "RW";
		const char* const FoolsWord = "FOOLS";
		const char* const ClassicWord = "CLASSIC";
		const char* const ExpansionWord = "XP";
		const char* const SocketsWord = "SOCK";
		const char* const LevelWord = "ILVL";
		const char* const RuneWord = "RUNE";
		const char* const GemWord = "GEM";
		const char* const GemTypeWord = "GEMTYPE";
		const char* const FilterWord = "FILTLVL";
		const char* const CharWord = "CLVL";
		const char* const DifficultyWord = "DIFF";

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

		// The word a node is the opposite of, where it is the opposite of one.
		bool IsNot(const Node& node, const char* word) {
			return node.kind == Node::Not && node.children.size() == 1 &&
				IsLeaf(node.children[0], word);
		}

		// A word asked, or its opposite: yes, no, or neither of them.
		unsigned int Asked(const Node& node, const char* word) {
			return IsLeaf(node, word) ? Yes : IsNot(node, word) ? No : Either;
		}

		// The class asked for or against, 0 where the node asks neither.
		unsigned int CharClassAsked(const Node& node) {
			for (unsigned int each = 1; each <= CharClasses; each++) {
				unsigned int said = Asked(node, CharClassNames[each].word);
				if (said != Either)
					return said == Yes ? each : CharClasses + each;
			}
			return 0;
		}

		// A number asked of something, as a bound on a range that runs from
		// least to most. False where the bound it gives is already taken, or
		// lies outside the range.
		bool TakeBound(const StatRow& asked, int& min, int& max, int least = 0,
				int most = INT_MAX) {
			int bound = asked.op == '>' ? asked.value + 1 :
				asked.op == '<' ? asked.value - 1 : asked.value;
			if (bound < least || bound > most)
				return false;
			switch (asked.op) {
			case '>':
				if (min != NoBound)
					return false;
				min = bound;
				return true;
			case '<':
				if (max != NoBound)
					return false;
				max = bound;
				return true;
			default:
				if (min != NoBound || max != NoBound)
					return false;
				min = max = bound;
				return true;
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

		// One grade, or several any of which will do.
		bool TakeGrades(const Node& node, unsigned int& grades) {
			std::vector<Node> asked;
			if (node.kind == Node::Leaf)
				asked.push_back(node);
			else if (node.kind == Node::Or)
				asked = node.children;
			unsigned int taken = 0;
			for (const Node& each : asked) {
				unsigned int grade = 0;
				for (int i = 0; i < 3; i++)
					if (IsLeaf(each, GradeWords[i]))
						grade = 1u << i;
				if (grade == 0 || (taken & grade))
					return false;
				taken |= grade;
			}
			if (taken == 0)
				return false;
			grades = taken;
			return true;
		}

		// Numbers asked of things, any of which will do.
		bool TakeAlternatives(const Node& node, std::vector<StatRow>& stats) {
			if (node.kind != Node::Or || node.children.size() < 2)
				return false;
			std::vector<StatRow> rows;
			for (const Node& child : node.children) {
				StatRow asked;
				if (child.kind != Node::Leaf || !IsComparison(child.text, asked))
					return false;
				asked.orPrevious = !rows.empty();
				rows.push_back(asked);
			}
			stats.insert(stats.end(), rows.begin(), rows.end());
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

		void WriteYesNo(const char* word, unsigned int asked, std::vector<std::string>& parts) {
			if (asked == Yes)
				parts.push_back(word);
			else if (asked == No)
				parts.push_back(std::string("!") + word);
		}

		std::vector<std::string> WordsOf(const std::string& text) {
			std::vector<std::string> words;
			std::stringstream stream(text);
			std::string word;
			while (stream >> word)
				words.push_back(word);
			return words;
		}

		std::string Written(const StatRow& row) {
			return row.what + row.op + std::to_string(row.value);
		}
	}

	Rows::Rows() : quality(AnyQuality), grades(0), make(AnyMake), ethereal(EitherWay),
		identified(Either), runeword(Either), fools(Either),
		minSockets(NoBound), maxSockets(NoBound),
		minLevel(NoBound), maxLevel(NoBound), minRune(NoBound), maxRune(NoBound),
		minGem(NoBound), maxGem(NoBound), gemType(0), gameType(EitherGame),
		charClass(0), minFilter(NoBound), maxFilter(NoBound), minChar(NoBound),
		maxChar(NoBound), difficulty(0) {}

	bool Rows::operator==(const Rows& other) const {
		return items == other.items && notItems == other.notItems &&
			quality == other.quality && grades == other.grades && make == other.make &&
			ethereal == other.ethereal && identified == other.identified &&
			runeword == other.runeword && fools == other.fools &&
			minSockets == other.minSockets &&
			maxSockets == other.maxSockets && minLevel == other.minLevel &&
			maxLevel == other.maxLevel && minRune == other.minRune &&
			maxRune == other.maxRune && minGem == other.minGem && maxGem == other.maxGem &&
			gemType == other.gemType && stats == other.stats && gameType == other.gameType &&
			charClass == other.charClass &&
			minFilter == other.minFilter && maxFilter == other.maxFilter &&
			minChar == other.minChar && maxChar == other.maxChar &&
			difficulty == other.difficulty && more == other.more;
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

	bool IsComparison(const std::string& text, StatRow& asked) {
		size_t at = text.find_first_of("<=>");
		if (at == std::string::npos || at == 0)
			return false;
		std::string what = text.substr(0, at);
		std::string digits = text.substr(at + 1);
		if (!AllDigits(digits) || digits.length() > 9)
			return false;
		// A name the filter gives a number, a sum of them, or the two numbers a
		// stat with a second one is named by. A count of conditions is none of
		// these: what it counts is conditions of its own.
		if (!std::isupper((unsigned char)what[0]) || what.compare(0, 5, "COUNT") == 0)
			return false;
		for (char c : what)
			if (!std::isupper((unsigned char)c) && !std::isdigit((unsigned char)c) &&
					c != '+' && c != ',')
				return false;
		asked = StatRow(what, text[at], std::atoi(digits.c_str()));
		return true;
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
		bool haveItems = false;
		for (const Node& node : asked) {
			if (rows.quality == AnyQuality && node.kind == Node::Leaf) {
				bool taken = false;
				for (unsigned int quality = NonMagic; quality < QualityCount; quality++) {
					if (node.text == Qualities[quality].word) {
						rows.quality = quality;
						taken = true;
						break;
					}
				}
				if (taken)
					continue;
			}

			// The things an item is or is not.
			unsigned int said = Asked(node, EtherealWord);
			if (said != Either && rows.ethereal == EitherWay) {
				rows.ethereal = said == Yes ? IsEthereal : NotEthereal;
				continue;
			}
			said = Asked(node, IdentifiedWord);
			if (said != Either && rows.identified == Either) {
				rows.identified = said;
				continue;
			}
			said = Asked(node, RunewordWord);
			if (said != Either && rows.runeword == Either) {
				rows.runeword = said;
				continue;
			}
			said = Asked(node, FoolsWord);
			if (said != Either && rows.fools == Either) {
				rows.fools = said;
				continue;
			}
			if (rows.make == AnyMake) {
				unsigned int make = Asked(node, "SUP") == Yes ? Superior :
					Asked(node, "SUP") == No ? NotSuperior :
					Asked(node, "INF") == Yes ? Inferior :
					Asked(node, "INF") == No ? NotInferior : AnyMake;
				if (make != AnyMake) {
					rows.make = make;
					continue;
				}
			}
			if (rows.gameType == EitherGame) {
				unsigned int classic = Asked(node, ClassicWord);
				unsigned int expansion = Asked(node, ExpansionWord);
				if (classic != Either || expansion != Either) {
					rows.gameType = (classic == Yes || expansion == No) ? Classic : Expansion;
					continue;
				}
			}
			if (rows.charClass == 0) {
				rows.charClass = CharClassAsked(node);
				if (rows.charClass != 0)
					continue;
			}
			if (rows.grades == 0 && TakeGrades(node, rows.grades))
				continue;

			// A number asked of something: of one of the things that has a row
			// of its own, or else of anything, as a stat row.
			StatRow number;
			if (node.kind == Node::Leaf && IsComparison(node.text, number)) {
				bool taken =
					(number.what == SocketsWord && TakeBound(number, rows.minSockets, rows.maxSockets)) ||
					(number.what == LevelWord && TakeBound(number, rows.minLevel, rows.maxLevel)) ||
					(number.what == RuneWord &&
						TakeBound(number, rows.minRune, rows.maxRune, 1, (int)Runes)) ||
					(number.what == GemWord &&
						TakeBound(number, rows.minGem, rows.maxGem, 1, (int)GemGrades)) ||
					(number.what == FilterWord && TakeBound(number, rows.minFilter, rows.maxFilter)) ||
					(number.what == CharWord && TakeBound(number, rows.minChar, rows.maxChar));
				if (!taken && number.what == GemTypeWord && number.op == '=' &&
						rows.gemType == 0 && number.value >= 1 && number.value <= (int)GemTypes) {
					rows.gemType = (unsigned int)number.value;
					taken = true;
				}
				if (!taken && number.what == DifficultyWord && number.op == '=' &&
						rows.difficulty == 0 && number.value >= 0 &&
						number.value < (int)Difficulties) {
					rows.difficulty = (unsigned int)number.value + 1;
					taken = true;
				}
				if (!taken)
					rows.stats.push_back(number);
				continue;
			}
			if (TakeAlternatives(node, rows.stats))
				continue;

			if (!haveItems && TakeItems(node, rows.items)) {
				haveItems = true;
				continue;
			}
			// An item it must not be. There can be any number of these.
			if (node.kind == Node::Not && node.children.size() == 1 &&
					node.children[0].kind == Node::Leaf &&
					IsItemWord(node.children[0].text)) {
				rows.notItems += (rows.notItems.empty() ? "" : " ") + node.children[0].text;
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

		std::vector<std::string> items = WordsOf(rows.items);
		if (items.size() == 1) {
			parts.push_back(items[0]);
		} else if (!items.empty()) {
			std::string any = "(";
			for (size_t i = 0; i < items.size(); i++)
				any += (i ? " OR " : "") + items[i];
			parts.push_back(any + ")");
		}
		for (const std::string& item : WordsOf(rows.notItems))
			parts.push_back("!" + item);

		if (rows.quality > AnyQuality && rows.quality < QualityCount)
			parts.push_back(Qualities[rows.quality].word);

		std::vector<std::string> grades;
		for (int i = 0; i < 3; i++)
			if (rows.grades & (1u << i))
				grades.push_back(GradeWords[i]);
		if (grades.size() == 1) {
			parts.push_back(grades[0]);
		} else if (!grades.empty()) {
			std::string any = "(";
			for (size_t i = 0; i < grades.size(); i++)
				any += (i ? " OR " : "") + grades[i];
			parts.push_back(any + ")");
		}

		if (rows.make > AnyMake && rows.make < MakeCount)
			parts.push_back(Makes[rows.make].word);
		if (rows.ethereal == IsEthereal)
			parts.push_back(EtherealWord);
		else if (rows.ethereal == NotEthereal)
			parts.push_back(std::string("!") + EtherealWord);
		WriteYesNo(IdentifiedWord, rows.identified, parts);
		WriteYesNo(RunewordWord, rows.runeword, parts);
		WriteYesNo(FoolsWord, rows.fools, parts);
		WriteBounds(SocketsWord, rows.minSockets, rows.maxSockets, parts);
		WriteBounds(LevelWord, rows.minLevel, rows.maxLevel, parts);
		WriteBounds(RuneWord, rows.minRune, rows.maxRune, parts);
		WriteBounds(GemWord, rows.minGem, rows.maxGem, parts);
		if (rows.gemType >= 1 && rows.gemType <= GemTypes)
			parts.push_back(std::string(GemTypeWord) + "=" + std::to_string(rows.gemType));

		// An expansion game is written as not a classic one, as the shipped
		// filter writes it.
		if (rows.gameType == Expansion)
			parts.push_back(std::string("!") + ClassicWord);
		else if (rows.gameType == Classic)
			parts.push_back(ClassicWord);
		if (rows.charClass >= 1 && rows.charClass <= CharClassChoices)
			parts.push_back(CharClassNames[rows.charClass].word);
		WriteBounds(FilterWord, rows.minFilter, rows.maxFilter, parts);
		WriteBounds(CharWord, rows.minChar, rows.maxChar, parts);
		if (rows.difficulty >= 1 && rows.difficulty <= Difficulties)
			parts.push_back(std::string(DifficultyWord) + "=" +
				std::to_string(rows.difficulty - 1));

		// After every row of its own, so that a number asked twice of one thing is
		// read back into the same two places: the row first, then here.
		// A run of rows each asked as an alternative to the one before is one
		// bracketed group, any of which will do.
		for (size_t i = 0; i < rows.stats.size(); ) {
			size_t end = i + 1;
			while (end < rows.stats.size() && rows.stats[end].orPrevious)
				end++;
			if (end - i == 1) {
				parts.push_back(Written(rows.stats[i]));
			} else {
				std::string any = "(";
				for (size_t each = i; each < end; each++)
					any += (each > i ? " OR " : "") + Written(rows.stats[each]);
				parts.push_back(any + ")");
			}
			i = end;
		}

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

	const char* MakeLabel(unsigned int make) {
		return make < MakeCount ? Makes[make].label : "";
	}

	const char* GameTypeLabel(unsigned int gameType) {
		return gameType < GameTypeCount ? GameTypeLabels[gameType] : "";
	}

	bool Backwards(int min, int max) {
		return min != NoBound && max != NoBound && min > max;
	}

	void KeepInOrder(unsigned int& min, unsigned int& max, bool minMoved) {
		if (min == 0 || max == 0 || min <= max)
			return;
		if (minMoved)
			max = min;
		else
			min = max;
	}

	const char* RuneLabel(unsigned int rune) {
		return rune <= Runes ? RuneLabels[rune] : "";
	}

	const char* GemGradeLabel(unsigned int grade) {
		return grade <= GemGrades ? GemGradeLabels[grade] : "";
	}

	const char* GemTypeLabel(unsigned int gemType) {
		return gemType <= GemTypes ? GemTypeLabels[gemType] : "";
	}

	const char* DifficultyLabel(unsigned int difficulty) {
		return difficulty <= Difficulties ? DifficultyLabels[difficulty] : "";
	}

	const char* CharClassLabel(unsigned int charClass) {
		return charClass <= CharClassChoices ? CharClassNames[charClass].label : "";
	}
}
