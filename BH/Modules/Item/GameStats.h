#pragma once
#include <string>
#include <vector>
#include "LabelTokens.h"

/*
 * Every stat the game has, by the number ItemStatCost.txt gives it, for finding
 * one by what it is called.
 *
 * A filter names a stat that has no word of its own by its number, which nobody
 * knows. What a stat is called here is the game's own wording for it, as the
 * Codex has it, and no two are called the same.
 *
 * Read out of the game's tables the first time they and the strings that word
 * them are both in, and kept. Empty, and answering for nothing, until then.
 */
namespace GameStats {
	// Whose stat is asked about.
	enum Holder { OfItem, OfCharacter };

	// All of them, in the order of their numbers.
	const std::vector<LabelTokens::StatEntry>& All();

	// The ones what is typed could be, best first, as LabelTokens finds them.
	//
	// Words find the stats the holder can have, and with nothing typed those are
	// all there, by name. Left out are those nothing words, and those held for
	// one skill, class or monster at a time, which a number alone does not ask
	// about. Digits are the start of a number, of any stat there is.
	std::vector<const LabelTokens::StatEntry*> Matching(const std::string& typed, Holder holder);

	// What a stat is called, or nothing where there is none by that number.
	std::string Label(int number);

	// How many the game holds for each one it shows: 256 for life, mana and
	// stamina, and 1 for nearly everything else.
	int Scale(int number);
}
