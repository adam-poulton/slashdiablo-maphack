#pragma once
#include <bitset>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>
#include "ItemFacts.h"

/*
 * The bases the game's tables describe, each an item code and its row, and sets
 * of them.
 *
 * Much of what a rule asks is settled by an item's base before anything is known
 * of the item itself: one of code amu is an amulet, whatever it rolled. These
 * are what a rule is put to ahead of time, to find which bases it could ever
 * match an item of.
 *
 * Pure, so it can be tested without the game.
 */
class ItemBases {
	public:
		// More than the game has. A base past these is not told apart, and is None.
		static const unsigned int Most = 1024;
		static const unsigned int None = 0xffffffff;

		typedef std::bitset<Most> Set;

		ItemBases() {}

		// The rows of the tables by item code. They have to outlive this.
		explicit ItemBases(const std::map<std::string, ItemAttributes*>& rows);

		unsigned int Count() const { return (unsigned int)bases.size(); }
		const Set& Every() const { return every; }

		// The bases of which something is true, asked of an item of each of which
		// nothing but its code and its row is known.
		template <typename Question>
		Set Where(Question question) const {
			Set yes;
			ItemFacts item = {};
			for (unsigned int i = 0; i < bases.size(); i++) {
				item.attrs = bases[i].row;
				std::copy(bases[i].code, bases[i].code + 4, item.code);
				if (question(item))
					yes.set(i);
			}
			return yes;
		}

		// The base of an item code, or no base where the tables have none by it.
		Set Called(const char* code) const;

		// Which of these an item is of, or None where its row is not one of theirs:
		// a copy of one can have been changed since.
		unsigned int Of(const ItemFacts& facts) const;

	private:
		struct Base {
			char code[4];
			ItemAttributes* row;
		};

		std::vector<Base> bases;
		std::unordered_map<unsigned int, unsigned int> places;		// by code
		Set every;
};

// What the bases settle about a condition: those an item of could satisfy it,
// and those every item of does.
struct BaseAnswers {
	ItemBases::Set may;
	ItemBases::Set must;
};
