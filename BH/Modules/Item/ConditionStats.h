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
 * Pure. A skill's name is the game's, and is asked for through whatever is
 * handed in.
 */
namespace ConditionStats {
	// What the number on the end of a stat's word picks out.
	enum Param {
		NoParam,
		SkillParam,		// a skill, by its row in skills.txt
		TabParam,		// a tab of a class's skills
		ClassParam,		// a class
		NumberParam		// a stat, by its row in ItemStatCost.txt
	};

	struct Kind {
		const char* word;		// as the filter writes it, ahead of any number
		const char* label;		// as it is offered
		Param param;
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

	// What the game calls a skill, or nothing where it has none by that number.
	typedef std::function<std::string(int skill)> SkillNamer;

	// What a stat's word is shown as: "Faster cast rate", "Assassin traps
	// skills", "Lightning Sentry". A sum is its parts with plus signs between
	// them, and a word that is none of these is shown as it is written.
	std::string Label(const std::string& what, const SkillNamer& skillName);

	// What a row asks, in a few words: "Faster cast rate 20+", "Life 40",
	// "Sockets under 3".
	std::string Describe(const ConditionRows::StatRow& row, const SkillNamer& skillName);
}
