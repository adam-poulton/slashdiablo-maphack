#pragma once
#include <string>
#include <vector>

/*
 * How the settings window's search finds a setting. Kept apart from the
 * registry and from every hook, so it can be worked through without a game.
 */
namespace Settings {
namespace Search {

// What a setting is found by, in lower case: its own words (its name, its
// config key and the like), where it is (its page and its section), and what
// it does (its help). A row with all three empty is found by nothing.
struct Fields {
	std::string own;
	std::string place;
	std::string about;
};

inline std::string Lower(std::string text) {
	for (char& c : text) {
		if (c >= 'A' && c <= 'Z')
			c = (char)(c - 'A' + 'a');
	}
	return text;
}

// The words of a query, in lower case, split where it has spaces.
inline std::vector<std::string> Words(const std::string& query) {
	std::vector<std::string> words;
	std::string word;
	for (char c : Lower(query)) {
		if (c != ' ' && c != '\t') {
			word += c;
		} else if (!word.empty()) {
			words.push_back(word);
			word.clear();
		}
	}
	if (!word.empty())
		words.push_back(word);
	return words;
}

inline bool IsWordCharacter(char c) {
	return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

// Whether a word of a query starts a word somewhere in a text.
inline bool StartsAWord(const std::string& text, const std::string& word) {
	for (size_t at = text.find(word); at != std::string::npos; at = text.find(word, at + 1)) {
		if (at == 0 || !IsWordCharacter(text[at - 1]))
			return true;
	}
	return false;
}

// Whether a setting is one a query asks for: every word of the query is found,
// each in whichever field it is in. A word is found anywhere in the setting's
// own words, as "col" is in "border color", but only at the start of a word in
// where it is and what it does: the help is long, and a fragment inside one of
// its words would bring back settings nobody asked for. No words ask for
// nothing.
inline bool Matches(const std::vector<std::string>& words, const Fields& fields) {
	if (words.empty())
		return false;
	for (const std::string& word : words) {
		if (fields.own.find(word) == std::string::npos &&
				!StartsAWord(fields.place, word) && !StartsAWord(fields.about, word))
			return false;
	}
	return true;
}

}
}
