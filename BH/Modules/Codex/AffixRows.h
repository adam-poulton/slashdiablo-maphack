#pragma once
#include <string>
#include <vector>
#include "../../Catalogue/Source.h"

/*
 * What the Affixes panel lists, and which of it a search leaves: every prefix
 * and then every suffix the catalogue holds, each with the words it is found
 * by. Kept apart from the panel so that it is worked out, and tested, without
 * anything being drawn.
 */
namespace AffixRows {

	// Which of the affixes are listed, in the order the panel offers them.
	enum Kind { Both, Prefixes, Suffixes, KindCount };
	extern const char* const KindNames[KindCount];

	struct Row {
		const Catalogue::Source* source;
		bool prefix;

		// Everything the row is found by, lowercase: its name, whether it goes
		// in front or behind, each kind of base it rolls on, what it grants and
		// what is noted of it. The kinds of base are the ones it reaches rather
		// than the ones its table words them as, so "gloves" finds an affix of
		// any armour and passes over one of any armour but gloves.
		std::string search;
	};

	// Every prefix, then every suffix, each in the order given. The sources are
	// held by address, so they outlive the rows.
	std::vector<Row> Every(const std::vector<Catalogue::Source>& prefixes,
		const std::vector<Catalogue::Source>& suffixes);

	// Every kind of base the rows name as one they roll on, once each and in
	// the order of the alphabet: what the rows can be narrowed to. The kinds
	// under those, which no row names, are left out, being most of the list
	// and found by the search.
	std::vector<std::string> BaseTypes(const std::vector<Row>& rows);

	// The rows of a kind that a search leaves, by their place in rows. A search
	// is words, lowercase, and a row is left when it has every one of them
	// somewhere in what it is found by, in any order. Given kinds of base, as
	// BaseTypes names them, a row is left only when it reaches one of them.
	std::vector<unsigned int> Matching(const std::vector<Row>& rows, unsigned int kind,
		const std::string& search,
		const std::vector<std::string>& types = std::vector<std::string>());

	// The affix levels a source rolls at: "45" from 45 up, and "1-7" where the
	// game stops rolling it past 7.
	std::string LevelText(const Catalogue::Source& source);

}
