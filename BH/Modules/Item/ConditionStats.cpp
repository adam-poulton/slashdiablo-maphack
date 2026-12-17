#include "ConditionStats.h"
#include <cctype>
#include <cstdlib>
#include <sstream>

namespace ConditionStats {
	namespace {
		// The words the filter reads as a number asked of an item, of the
		// character or of the game (ItemFilter.cpp, Condition::BuildConditions).
		const Kind Offered[] = {
			{ "FCR", "Faster cast rate", NoParam },
			{ "IAS", "Increased attack speed", NoParam },
			{ "FHR", "Faster hit recovery", NoParam },
			{ "FBR", "Faster block rate", NoParam },
			{ "FRW", "Faster run and walk", NoParam },
			{ "MFIND", "Magic find", NoParam },
			{ "GFIND", "Gold find", NoParam },
			{ "RES", "All resistances", NoParam },
			{ "FRES", "Fire resistance", NoParam },
			{ "CRES", "Cold resistance", NoParam },
			{ "LRES", "Lightning resistance", NoParam },
			{ "PRES", "Poison resistance", NoParam },
			{ "LIFE", "Life", NoParam },
			{ "MANA", "Mana", NoParam },
			{ "STR", "Strength", NoParam },
			{ "DEX", "Dexterity", NoParam },
			{ "ED", "Enhanced damage or defense", NoParam },
			{ "DEF", "Defense", NoParam },
			{ "MINDMG", "Minimum damage", NoParam },
			{ "MAXDMG", "Maximum damage", NoParam },
			{ "AR", "Attack rating", NoParam },
			{ "ARPER", "Attack rating bonus", NoParam },
			{ "ALLSK", "All skills", NoParam },
			{ "CLSK", "Class skills", ClassParam },
			{ "TABSK", "Skill tab", TabParam },
			{ "SK", "Skill", SkillParam },
			{ "OS", "Skill for any class", SkillParam },
			{ "CHSK", "Skill charges", SkillParam },
			{ "GOODSK", "Wanted class skills", NoParam },
			{ "GOODTBSK", "Wanted skill tabs", NoParam },
			{ "REPLIFE", "Replenish life", NoParam },
			{ "MAEK", "Mana after each kill", NoParam },
			{ "DTM", "Damage taken goes to mana", NoParam },
			{ "REPAIR", "Repairs durability", NoParam },
			{ "REPQUANT", "Replenishes quantity", NoParam },
			{ "MAXDUR", "Enhanced durability", NoParam },
			{ "SOCK", "Sockets", NoParam },
			{ "USEDSOCK", "Filled sockets", NoParam },
			{ "ILVL", "Item level", NoParam },
			{ "ALVL", "Affix level", NoParam },
			{ "CRAFTALVL", "Crafted affix level", NoParam },
			{ "QLVL", "Quality level", NoParam },
			{ "LVLREQ", "Required level", NoParam },
			{ "PRICE", "Sell price", NoParam },
			{ "GOLD", "Gold amount", NoParam },
			{ "RUNE", "Rune number", NoParam },
			{ "GEM", "Gem grade", NoParam },
			{ "GEMTYPE", "Gem type", NoParam },
			{ "AREALVL", "Area level", NoParam },
			{ "AREAID", "Area number", NoParam },
			{ "CLVL", "Character level", NoParam },
			{ "DIFF", "Difficulty", NoParam },
			{ "FILTLVL", "Filter level", NoParam },
			{ "STAT", "Other item stat", StatParam },
			{ "CHARSTAT", "Character stat", StatParam },
		};

		const Choice ClassNames[] = {
			{ 0, "Amazon" }, { 1, "Sorceress" }, { 2, "Necromancer" }, { 3, "Paladin" },
			{ 4, "Barbarian" }, { 5, "Druid" }, { 6, "Assassin" },
		};

		// A tab is numbered by its class, eight to a class, and its place there.
		const Choice TabNames[] = {
			{ 0, "Amazon bow and crossbow" }, { 1, "Amazon passive and magic" },
			{ 2, "Amazon javelin and spear" },
			{ 8, "Sorceress fire" }, { 9, "Sorceress lightning" }, { 10, "Sorceress cold" },
			{ 16, "Necromancer curses" }, { 17, "Necromancer poison and bone" },
			{ 18, "Necromancer summoning" },
			{ 24, "Paladin combat" }, { 25, "Paladin offensive auras" },
			{ 26, "Paladin defensive auras" },
			{ 32, "Barbarian combat" }, { 33, "Barbarian masteries" },
			{ 34, "Barbarian warcries" },
			{ 40, "Druid summoning" }, { 41, "Druid shape shifting" },
			{ 42, "Druid elemental" },
			{ 48, "Assassin traps" }, { 49, "Assassin shadow disciplines" },
			{ 50, "Assassin martial arts" },
		};

		bool AllDigits(const std::string& text) {
			if (text.empty())
				return false;
			for (char c : text)
				if (!std::isdigit((unsigned char)c))
					return false;
			return true;
		}

		const char* ChoiceLabel(const std::vector<Choice>& choices, int number) {
			for (const Choice& choice : choices)
				if (choice.number == number)
					return choice.label;
			return NULL;
		}
	}

	const std::vector<Kind>& Kinds() {
		static const std::vector<Kind> kinds(Offered, Offered + sizeof(Offered) / sizeof(Offered[0]));
		return kinds;
	}

	const std::vector<Choice>& Classes() {
		static const std::vector<Choice> classes(ClassNames,
			ClassNames + sizeof(ClassNames) / sizeof(ClassNames[0]));
		return classes;
	}

	const std::vector<Choice>& Tabs() {
		static const std::vector<Choice> tabs(TabNames,
			TabNames + sizeof(TabNames) / sizeof(TabNames[0]));
		return tabs;
	}

	const std::vector<std::string>& SumWords() {
		// The filter's own list (ItemFilter.h, COMBO_STATS).
		static const std::vector<std::string> words = { "LIFE", "MANA", "STR", "DEX", "FRES",
			"CRES", "LRES", "PRES", "MINDMG", "MAXDMG" };
		return words;
	}

	bool SplitSum(const std::string& what, std::vector<std::string>& parts) {
		std::vector<std::string> read;
		std::stringstream stream(what);
		std::string part;
		const std::vector<std::string>& words = SumWords();
		while (std::getline(stream, part, '+')) {
			bool known = false;
			for (const std::string& word : words)
				known = known || word == part;
			if (!known)
				return false;
			read.push_back(part);
		}
		if (read.size() < 2 || what.empty() || what.back() == '+')
			return false;
		parts = read;
		return true;
	}

	bool Split(const std::string& what, unsigned int& kind, int& param) {
		const std::vector<Kind>& kinds = Kinds();
		// The whole word first, so that a stat whose word ends where another's
		// begins is not taken for the other with a number.
		for (unsigned int i = 0; i < kinds.size(); i++) {
			if (kinds[i].param == NoParam && what == kinds[i].word) {
				kind = i;
				param = 0;
				return true;
			}
		}
		// Then a word with a number on its end, the longest word that fits.
		bool found = false;
		size_t longest = 0;
		for (unsigned int i = 0; i < kinds.size(); i++) {
			if (kinds[i].param == NoParam)
				continue;
			std::string word = kinds[i].word;
			if (what.compare(0, word.length(), word) != 0 || word.length() <= longest ||
					!AllDigits(what.substr(word.length())))
				continue;
			found = true;
			longest = word.length();
			kind = i;
			param = std::atoi(what.substr(word.length()).c_str());
		}
		return found;
	}

	std::string Join(unsigned int kind, int param) {
		const std::vector<Kind>& kinds = Kinds();
		if (kind >= kinds.size())
			return std::string();
		if (kinds[kind].param == NoParam)
			return kinds[kind].word;
		return kinds[kind].word + std::to_string(param < 0 ? 0 : param);
	}

	std::string Label(const std::string& what, const Names& names) {
		// A sum is said as its parts.
		if (what.find('+') != std::string::npos) {
			std::string said, part;
			std::stringstream parts(what);
			while (std::getline(parts, part, '+'))
				said += (said.empty() ? "" : " + ") + Label(part, names);
			return said;
		}

		unsigned int kind = 0;
		int param = 0;
		if (!Split(what, kind, param))
			return what;
		const Kind& named = Kinds()[kind];
		switch (named.param) {
		case SkillParam: {
			std::string skill = names.skill ? names.skill(param) : std::string();
			if (skill.empty())
				skill = "Skill " + std::to_string(param);
			if (std::string(named.word) == "CHSK")
				return skill + " charges";
			if (std::string(named.word) == "OS")
				return skill + " (any class)";
			return skill;
		}
		case TabParam: {
			const char* tab = ChoiceLabel(Tabs(), param);
			return tab ? std::string(tab) + " skills" : "Skill tab " + std::to_string(param);
		}
		case ClassParam: {
			const char* one = ChoiceLabel(Classes(), param);
			return one ? std::string(one) + " skills" : "Class " + std::to_string(param) + " skills";
		}
		case StatParam: {
			const bool character = std::string(named.word) == "CHARSTAT";
			std::string stat = names.stat ? names.stat(param) : std::string();
			if (stat.empty())
				return (character ? "Character stat " : "Stat ") + std::to_string(param);
			return character ? stat + " (character)" : stat;
		}
		default:
			return named.label;
		}
	}

	bool Shown(char op, int value, int scale, int& shown) {
		// More than one less is at least.
		const int held = op == '>' ? value + 1 : value;
		if (scale < 1 || held % scale != 0)
			return false;
		shown = held / scale;
		return true;
	}

	int Held(char op, int shown, int scale) {
		if (op == '>')
			return (shown > 0 ? shown : 1) * scale - 1;
		return shown * scale;
	}

	std::string Describe(const ConditionRows::StatRow& row, const Names& names) {
		unsigned int kind = 0;
		int param = 0, shown = 0;
		const bool scaled = names.scale && Split(row.what, kind, param) &&
			Kinds()[kind].param == StatParam;
		if (!Shown(row.op, row.value, scaled ? names.scale(param) : 1, shown))
			return row.what + row.op + std::to_string(row.value);
		std::string said = Label(row.what, names) + " ";
		switch (row.op) {
		case '>': return said + std::to_string(shown) + "+";
		case '<': return said + "under " + std::to_string(shown);
		default: return said + std::to_string(shown);
		}
	}
}
