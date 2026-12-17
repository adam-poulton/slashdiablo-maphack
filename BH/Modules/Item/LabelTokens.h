#pragma once
#include <string>
#include <vector>

/*
 * The tokens a label or a description can hold, such as %ILVL% or %RED%, each
 * with what it is written as and what it stands for, and how a token being
 * typed is found and finished.
 *
 * What a token is swapped for is worked out where an item is named
 * (SubstituteNameVariables), and for a made-up item by ItemSample. This is
 * what is offered to whoever writes one.
 *
 * Pure.
 */
namespace LabelTokens {
	enum Kind { Item, Gem, Rune, Stat, Layout, Colour };

	// Where the text being written goes. A description is built from nothing,
	// so %NAME% stands for nothing in one.
	enum Where { InLabel, InDescription };

	struct Token {
		const char* key;			// without its percent signs
		Kind kind;
		const char* help;			// what it stands for, as a sentence or two

		// What the token is written as in full, and what it is listed as: a
		// stat's token is shown with an n where its number goes.
		std::string Written() const;
		std::string Shown() const;

		// How far into Written() the caret is left once the token is put in:
		// past the end, or where a stat's number goes.
		size_t Caret() const;

		// Whether what is put in still has a part to fill, as a stat's number,
		// which is offered next.
		bool Unfinished() const { return kind == Stat; }
	};

	// Every token, in the order they are listed: the item's own, then what
	// lays the text out, then the colours.
	const std::vector<Token>& All();

	// What a kind of token is called, for a list to say beside it.
	const char* KindName(Kind kind);

	// The palette colour the older filter marks the map in for a colour, which
	// stands for the colour where a box of it is drawn. -1 for any other token.
	int MapColor(const Token& token);

	// The token the caret is in while it is being typed: an opening percent
	// sign and the word after it. Its run reaches to the end of that word, past
	// the caret, and takes in a closing percent sign right after it, so that a
	// token finished from inside a word that is already written is not written
	// twice. False where the caret is not in one.
	//
	// A percent sign opens a token where an even number come before it: one
	// that comes after an odd number closes the token before it.
	struct Typed {
		size_t from;			// where the opening percent sign is
		size_t length;			// the run a finished token takes the place of
		std::string word;		// what is typed between the sign and the caret
	};
	bool TypedAt(const std::string& text, size_t caret, Typed& typed);

	// The tokens a word typed so far could be, best first: those that start
	// with it, then those with a part that does, as DARK_GREEN has GREEN, then
	// those with it anywhere. Any case. All of them for an empty word.
	std::vector<const Token*> Matching(const std::string& word, Where where);

	// A stat a %STAT-n% token can name: its number in ItemStatCost.txt, what
	// it reads as, the name the table gives it, and its description.
	struct StatEntry {
		int number;
		std::string label;
		std::string stat;
		std::string help;
		std::string also;		// what else players call it, to find it by
	};

	// Whether the word being typed is a stat's token, and what is typed after
	// its STAT-, which is the stat's number or the start of one, or words to
	// find a stat by.
	bool TypingStat(const std::string& word, std::string& typed);

	// The stats what is typed after STAT- could be, best first, out of stats in
	// the order of their numbers. Digits are the start of a stat's number, and
	// keep that order. Anything else is found in what the stat reads as, in its
	// name or in what else it is called, in any case: those whose label starts
	// with it, then those with a word that does, then the rest. All of them for
	// nothing typed.
	std::vector<const StatEntry*> MatchingStats(const std::string& typed,
		const std::vector<StatEntry>& stats);

	// A stat's token in full, as %STAT-39%.
	std::string WrittenStat(int number);
}
