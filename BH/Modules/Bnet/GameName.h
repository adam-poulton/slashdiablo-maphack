#pragma once
#include <string>
#include <vector>

/*
 * The name put in the lobby's game name box. Kept as a place in the list, and
 * written to the settings file by name.
 */
namespace GameName {

enum Fill { Nothing, LastGame, NextGame };

// The longest name the game takes.
const size_t MaxLength = 15;

inline std::vector<std::string> Names() {
	return { "Off", "Last game", "Next game" };
}

// A settings file last saved by BH 1.10 or earlier has switches in place of the
// list. The next game's name was filled in whether or not the last one's was.
inline Fill FromSwitches(bool last, bool next) {
	if (next)
		return NextGame;
	return last ? LastGame : Nothing;
}

// The name after this one in a series: its number and one, or 1 again once that
// is too long to fit. A name with no number after a word is not in a series.
inline std::string After(const std::string& name) {
	const size_t word = name.find_last_not_of("0123456789");
	if (word == std::string::npos || word + 1 == name.size() || name.size() > MaxLength)
		return name;
	const std::string series = name.substr(0, word + 1);
	const std::string next = series + std::to_string(std::stoull(name.substr(word + 1)) + 1);
	return next.size() <= MaxLength ? next : series + "1";
}

}
