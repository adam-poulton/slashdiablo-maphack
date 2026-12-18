#pragma once
#include <map>
#include <string>
#include <vector>
#include "ItemFilter.h"
#include "ItemForge.h"

/*
 * Lines of a BH.cfg item filter as the Forge's filter says the same things.
 *
 * This is how rules are moved across: lines are pasted in, or a whole filter
 * file is read, and each comes out as a rule here, to be looked over before
 * anything is added. A line that ends by carrying on to the lines after it is
 * not a rule of the Forge's, which stops at the first that matches; it comes
 * out as a name part, which is what such a line nearly always is.
 *
 * A line that only describes an item comes out as a name part too. The older
 * filter finds an item's description by a walk of its own, apart from the walk
 * that names it, so such a line adds to whatever line names the item; as a
 * rule it would claim the item and keep that line from naming it.
 *
 * The lines are read by the code that reads BH.cfg, so what they ask and what
 * they do are understood here exactly as they are there.
 */
namespace ItemForge {
	struct Imported {
		enum Kind {
			IsRule,
			IsNamePart
		};

		Kind kind;
		Rule rule;			// switched off, to be looked over first
		NamePart part;		// switched off too

		Imported() : kind(IsRule) {}
	};

	// Reads one line, of the shape "ItemDisplay[condition]: what it does", with
	// or without a comment after it.
	//
	// A rule is put in the tier of the filter whose marker, ping level and
	// announcement are the line's, keeping a label of its own and taking the
	// tier's sound; with no such tier it sets its whole look. aliases is the
	// file's ConditionGroup entries, each of which is written out in full
	// wherever the condition names it.
	//
	// Answers false, with why in words, for text that is not such a line and for
	// a line the Forge has no way of saying.
	bool ImportLine(const std::string& line, const Filter& filter,
		const std::map<std::string, std::string>& aliases, Imported& imported,
		std::string* error = NULL);

	// One ItemDisplay line of a text being brought in, and what it would be.
	struct ImportEntry {
		enum Status {
			Ready,
			AlreadyIn,		// the filter, or a line before it, does the same
			Refused
		};

		unsigned int line;		// counted from 1
		std::string text;		// as written, without the spaces around it
		bool commentedOut;		// behind //, so the older filter never reads it
		std::string heading;	// the #region it is under, empty for none
		Status status;
		std::string reason;		// in words, for one already in or refused
		Imported imported;		// named, switched off; for one not refused
		bool take;				// whether it is added; to begin with, one ready and not commented out

		ImportEntry() : line(0), commentedOut(false), status(Ready), take(false) {}
	};

	// Every ItemDisplay line of a text, in order, those commented out included.
	//
	// The text's own ConditionGroup lines are written out wherever a line names
	// them, ahead of the aliases given. A rule or name part takes its name from
	// the comment at the end of its line, or else from a comment line over the
	// lines it heads, up to the next blank line. "// #region - Runes" puts the
	// lines up to "// #endregion" under the heading "Runes".
	//
	// A line whose condition the filter cannot read with these settings is
	// refused, with why.
	std::vector<ImportEntry> ReadImport(const std::string& text, const Filter& filter,
		const std::map<std::string, std::string>& aliases, const ItemFilterSettings& settings);

	// Which of the entries are listed, by what became of them.
	enum ImportShow {
		ShowAll,
		ShowNew,
		ShowAlreadyIn,
		ShowErrors,
		ImportShowCount
	};

	// Whether an entry is listed, with those commented out or without.
	bool IsListed(const ImportEntry& entry, ImportShow show, bool commented);

	// What each ImportShow is called, with how many entries it lists: "Errors 3".
	std::vector<std::string> ImportShowLabels(const std::vector<ImportEntry>& entries,
		bool commented);

	// What adding the entries taken made of a filter.
	struct ImportAdded {
		unsigned int rules;
		unsigned int nameParts;
		int firstGroup;			// the group the first rule went into, -1 for none
		unsigned int newGroups;

		ImportAdded() : rules(0), nameParts(0), firstGroup(-1), newGroups(0) {}
	};

	// Adds the entries taken, rules in their order and name parts after those
	// the filter has. One commented out comes in switched off, and the others
	// as enabled says.
	//
	// The rules go to the end of group into while no entry taken has a heading.
	// Otherwise, and where into is -1, they go into new groups after the
	// filter's: one for each run of lines under one heading, named by it, and
	// one named unheaded for each run under none, so their order is kept.
	ImportAdded AddImport(Filter& filter, const std::vector<ImportEntry>& entries, int into,
		const std::string& unheaded, bool enabled);

	// What adding the entries would do, in a sentence: what it adds, then what it
	// leaves out and why. added is what AddImport made of them.
	std::string DescribeImport(const std::vector<ImportEntry>& entries, const ImportAdded& added);

	// The same as the name of a draft: "Import 3 rules and 1 name part", and
	// "Import" for nothing.
	std::string ImportTitle(const ImportAdded& added);

	// What an entry not refused is made into, in a few words: "Rule", "Hiding
	// rule", "Rule in Runes" for one in a tier, or "Name part", with ", switched
	// off" after it for one commented out.
	std::string ImportBecomes(const ImportEntry& entry);
}
