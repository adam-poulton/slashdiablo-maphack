#pragma once
#include <string>

/*
 * What a stat is, for whoever is picking one for a %STAT-n% token: the game's
 * own text for it, which is the description docs/Stats.md lists it with, or a
 * few words for one the game has no text for.
 *
 * Reads the game's tables and strings, and nothing else of the game.
 */
namespace StatHelp {
	// The description of a stat by its name in ItemStatCost.txt, or empty for
	// one with none. The strings must be in (StatDescriptions::IsInitialized).
	std::string For(const std::string& stat);
}
