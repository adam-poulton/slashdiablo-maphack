#pragma once
#include <string>
#include <vector>

/*
 * What a condition asks, as the rows of a form.
 *
 * Nearly every rule asks the same few kinds of thing: which items, of what
 * quality and grade, ethereal or identified or not, with how many sockets, in
 * which game and at what filter level, and that a stat of the item is at least
 * or exactly some number. Those are read out of a condition into rows that can
 * be set without writing any of the filter's grammar, and whatever else the
 * condition asks is kept beside them as text, to be asked as well.
 *
 * The rows are a view of the condition and nothing more is kept: writing the
 * rows back gives a condition that asks what the one read did, with what it
 * asks put in the rows' order.
 */
namespace ConditionRows {
	// In the order they are offered in.
	enum Quality {
		AnyQuality,
		NonMagic,
		Magic,
		Rare,
		Set,
		Unique,
		Crafted,
		QualityCount
	};

	// Something an item is or is not, or that is not asked: ethereal,
	// identified, a runeword, with the Fool's mod.
	enum Ethereal {
		EitherWay,
		IsEthereal,
		NotEthereal,
		EtherealCount
	};
	enum YesNo {
		Either,
		Yes,
		No,
		YesNoCount
	};

	// The grades of a base, any of which can be asked for together.
	enum Grade {
		GradeNormal = 1 << 0,
		GradeExceptional = 1 << 1,
		GradeElite = 1 << 2,
		AllGrades = (1 << 3) - 1
	};

	// How well made a plain item is.
	enum Make {
		AnyMake,
		Superior,
		NotSuperior,
		Inferior,
		NotInferior,
		MakeCount
	};

	enum GameType {
		EitherGame,
		Expansion,
		Classic,
		GameTypeCount
	};

	const int NoBound = -1;

	// The most a rune's number, a gem's grade, a gem's type and a difficulty
	// count to, each from 1, with 0 for not asked.
	const unsigned int Runes = 33;
	const unsigned int GemGrades = 5;
	const unsigned int GemTypes = 7;
	const unsigned int Difficulties = 3;

	// The classes a character can be, counted from 1 in the game's order. Past
	// them, each again as the class it is not.
	const unsigned int CharClasses = 7;
	const unsigned int CharClassChoices = 2 * CharClasses;

	// One thing asked of a number the item has: a stat, a level, a price.
	struct StatRow {
		std::string what;	// as the filter names it: FCR, TABSK48, LRES+FRES
		char op;			// '>', '=' or '<'
		int value;
		// Asked as an alternative to the row before it, where the rows are
		// otherwise all asked.
		bool orPrevious;

		StatRow() : op('>'), value(0), orPrevious(false) {}
		StatRow(const std::string& what, char op, int value, bool orPrevious = false) :
			what(what), op(op), value(value), orPrevious(orPrevious) {}

		bool operator==(const StatRow& other) const {
			return what == other.what && op == other.op && value == other.value &&
				orPrevious == other.orPrevious;
		}
	};

	struct Rows {
		// Item codes and the filter's words for kinds of item, with spaces
		// between them. An item has to be any one of those in items, and none
		// of those in notItems.
		std::string items;
		std::string notItems;
		unsigned int quality;		// a Quality
		unsigned int grades;		// Grade bits, 0 for not asked
		unsigned int make;			// a Make
		unsigned int ethereal;		// an Ethereal
		unsigned int identified;	// a YesNo
		unsigned int runeword;		// a YesNo
		unsigned int fools;			// a YesNo
		int minSockets, maxSockets;	// NoBound for none
		int minLevel, maxLevel;		// the item's level
		int minRune, maxRune;		// a rune's number, El as 1 to Zod as Runes
		int minGem, maxGem;			// a gem's grade, chipped as 1 to perfect as GemGrades
		unsigned int gemType;		// 1 to GemTypes as GEMTYPE numbers them, 0 for any

		std::vector<StatRow> stats;

		// The game the item drops in, and not the item.
		unsigned int gameType;		// a GameType
		unsigned int charClass;		// 1 to CharClassChoices, 0 for any
		int minFilter, maxFilter;	// the filter level set
		int minChar, maxChar;		// the character's level
		unsigned int difficulty;	// 1 to Difficulties, 0 for any

		// Whatever else is asked, in the filter's grammar.
		std::string more;

		Rows();
		bool operator==(const Rows& other) const;
		bool operator!=(const Rows& other) const { return !(*this == other); }
	};

	// The rows a condition fills. Each row takes the first thing the condition
	// asks that it can hold; a number asked of something that has no row of its
	// own, or whose row is taken, is a stat row; and the rest is left as text.
	// A condition that cannot be read is all left as text.
	Rows Read(const std::string& condition);

	// The condition the rows amount to.
	std::string Write(const Rows& rows);

	// One of the filter's words for a kind of item, and what the kind is called.
	struct ItemKind {
		const char* word;
		const char* label;
	};

	// The kinds a condition can name by a word, armour then weapons.
	const std::vector<ItemKind>& ItemKinds();

	// Whether the word names an item or a kind of item: an item's code, or one
	// of the filter's words such as ARMOR or SWORD.
	bool IsItemWord(const std::string& word);

	// Whether the text is one number asked of one thing, such as FCR>19, and
	// what it asks.
	bool IsComparison(const std::string& text, StatRow& asked);

	const char* QualityLabel(unsigned int quality);		// as it is offered
	const char* EtherealLabel(unsigned int ethereal);
	const char* MakeLabel(unsigned int make);
	const char* GameTypeLabel(unsigned int gameType);
	// Whether a range has both ends and its lower end is past its upper one,
	// so that nothing lies in it.
	bool Backwards(int min, int max);

	// Brings one end of a range of runes or gem grades along with the other
	// when that other end is moved past it, so the range never runs backwards.
	// 0 at either end is no bound, which nothing is past.
	void KeepInOrder(unsigned int& min, unsigned int& max, bool minMoved);

	const char* RuneLabel(unsigned int rune);				// "Any" for 0
	const char* GemGradeLabel(unsigned int grade);			// "Any" for 0
	const char* GemTypeLabel(unsigned int gemType);			// "Any" for 0
	const char* DifficultyLabel(unsigned int difficulty);	// "Any" for 0
	const char* CharClassLabel(unsigned int charClass);		// "Any" for 0
}
