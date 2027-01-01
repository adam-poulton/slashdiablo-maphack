#pragma once
#include <functional>
#include <string>
#include <vector>
#include "ConditionRows.h"

/*
 * What the numbers a condition can ask about are called.
 *
 * A condition names a stat by a short word of the filter's, and some of them by
 * a word with a number on the end: SK271 is one skill, TABSK48 one tab of a
 * class's skills. These are the names to pick them by and to show them as, and
 * how such a word is taken apart and put back together.
 *
 * Pure. The names of skills and of stats with a number are the game's, and are
 * asked for through whatever is handed in.
 */
namespace ConditionStats {
	// What the number on the end of a stat's word picks out.
	enum Param {
		NoParam,
		SkillParam,		// a skill, by its row in skills.txt
		TabParam,		// a tab of a class's skills
		ClassParam,		// a class
		StatParam		// a stat, by its row in ItemStatCost.txt
	};

	struct Kind {
		const char* word;		// as the filter writes it, ahead of any number
		const char* label;		// as it is offered
		Param param;
		bool carried;			// a stat an item has, and not something worked out of it
	};

	// The stats offered by name, in the order they are offered.
	const std::vector<Kind>& Kinds();

	// A stat's word taken apart: which of Kinds() it is and the number on its
	// end. False for one that is none of them, such as a sum of several.
	bool Split(const std::string& what, unsigned int& kind, int& param);

	// And put back together.
	std::string Join(unsigned int kind, int param);

	// The stats that can be added together and their total asked about, as the
	// filter writes them, and a sum taken apart into them. False for a word
	// that is not two or more of these with plus signs between.
	const std::vector<std::string>& SumWords();
	bool SplitSum(const std::string& what, std::vector<std::string>& parts);

	struct Choice {
		int number;				// as the filter numbers it
		const char* label;
	};

	// The classes, and the tabs of their skills, in the order they are offered.
	const std::vector<Choice>& Classes();
	const std::vector<Choice>& Tabs();

	// What the game says of what is named by a number. Any of them can be left
	// out, and what it would name is said by its number.
	struct Names {
		// What a skill and a stat are called, or nothing where there is none by
		// that number.
		std::function<std::string(int skill)> skill;
		std::function<std::string(int stat)> stat;
		// How many the game holds of a stat for each one it shows.
		std::function<int(int stat)> scale;
	};

	// A number asked of a stat as it is shown, where the game holds scale for
	// each one: more than 2559 of life, held at 256, is at least 10. False where
	// what is asked is between two that can be shown. And back, with at least
	// none, which everything has, taken as at least one.
	bool Shown(char op, int value, int scale, int& shown);
	int Held(char op, int shown, int scale);

	// What a stat's word is shown as: "Faster cast rate", "Assassin traps
	// skills", "Lightning Sentry", "Life stolen per hit". A sum is its parts with
	// plus signs between them, and a word that is none of these is shown as it is
	// written.
	std::string Label(const std::string& what, const Names& names);

	// What a row asks, in a few words: "Faster cast rate 20+", "Life 40",
	// "Sockets under 3". A number that cannot be shown is said as it is written.
	std::string Describe(const ConditionRows::StatRow& row, const Names& names);
}
