#pragma once
#include <map>
#include <string>
#include "ItemForge.h"

/*
 * A line of a BH.cfg item filter as the Forge's filter says the same thing.
 *
 * This is how a rule is moved across: the line is pasted in and comes out as a
 * rule here, to be checked and switched on before the line is taken out of the
 * file. A line that ends by carrying on to the lines after it is not a rule of
 * the Forge's, which stops at the first that matches; it comes out as a name
 * part, which is what such a line nearly always is.
 *
 * The line is read by the code that reads BH.cfg, so what it asks and what it
 * does are understood here exactly as they are there.
 */
namespace ItemForge {
	struct Imported {
		enum Kind {
			IsRule,
			IsNamePart
		};

		Kind kind;
		Rule rule;			// switched off, to be looked over first
		NamePart part;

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
}
