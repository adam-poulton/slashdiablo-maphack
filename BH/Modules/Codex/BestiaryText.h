#pragma once
#include <string>
#include "../../Catalogue/Bestiary.h"

// How the codex writes what the bestiary holds, and reads what a player asks
// of it.
namespace BestiaryText {
	// "278", or "13,094-16,070" where the two ends differ.
	std::string Figures(const Bestiary::Range& range);

	// The same for a column of a list, which has no room for the longest: a
	// range that reaches six figures is written in thousands, "650k-660k".
	std::string BriefFigures(const Bestiary::Range& range);

	// The area levels a player asks to see. An end of zero is no limit.
	struct LevelSpan {
		int low, high;

		LevelSpan() : low(0), high(0) {};
		LevelSpan(int low, int high) : low(low), high(high) {};

		bool IsSet() const { return low > 0 || high > 0; }
		bool operator==(const LevelSpan& other) const { return low == other.low && high == other.high; }
		bool operator!=(const LevelSpan& other) const { return !(*this == other); }

		// Whether an area of this level is asked for. An area with no level, as a
		// town is, is asked for only while nothing is.
		bool Holds(int level) const;
	};

	// The span typed as its two ends. An end that is not a whole number above
	// zero is no limit.
	LevelSpan ReadSpan(const std::string& low, const std::string& high);

	// The span in words, to follow what it narrows: "level 80 to 85", "level 80
	// and above", "level 85 and below". Empty where nothing is asked for.
	std::string Describe(const LevelSpan& span);

	// What a monster is, beside its name: "Super unique - Demon".
	std::string KindLine(const Bestiary::Monster& monster);

	// What each of a monster's attacks does with so many players in the game,
	// one figure for each that differs: none for a monster that only casts or
	// shoots.
	std::vector<std::string> Damage(const Bestiary::Form& form, int players);

	// The players in a game as a list offers them, "1" to "8".
	std::vector<std::string> PlayerCounts();

	// How many more modifiers a super unique is given at random: as the line
	// that follows the ones it always has, or said whole where it has none.
	// Empty where it is given none.
	std::string RandomModifiers(const Bestiary::Monster& monster,
		Bestiary::Difficulty difficulty);

	// Whether a monster is listed at a difficulty: found somewhere at it, or
	// placed by nothing at any, when the tables alone answer for it.
	bool Listed(const Bestiary::Monster& monster, Bestiary::Difficulty difficulty);
}
