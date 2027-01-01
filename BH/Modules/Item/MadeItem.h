#pragma once
#include <string>
#include <vector>
#include "ConditionRows.h"
#include "ItemSample.h"
#include "../../ItemDescription.h"

/*
 * An item described by hand, as the fields of a form.
 *
 * It is kept as the condition only such an item meets, which is what ItemSample
 * makes one up from, and a condition can say more than a form has fields for. So a
 * field is read out of the condition as the sample would have it, and only one
 * that is changed is written back: whatever else the condition says stays as it is.
 *
 * Pure. What the game's tables say of an item is handed in.
 */
namespace MadeItem {
	// What one is dropped as, in the order it is offered in.
	enum Quality { Inferior, Normal, Superior, Magic, Rare, Set, Unique, Crafted, QualityCount };
	const char* QualityLabel(unsigned int quality);

	struct Fields {
		std::string code;			// of the item, or empty while none is named
		unsigned int quality;		// a Quality
		unsigned int sockets;
		unsigned int level;
		bool ethereal, identified, runeword;

		Fields() : quality(Normal), sockets(0), level(ItemSample::DefaultLevel), ethereal(false),
			identified(true), runeword(false) {}

		bool operator==(const Fields& other) const {
			return code == other.code && quality == other.quality && sockets == other.sockets &&
				level == other.level && ethereal == other.ethereal &&
				identified == other.identified && runeword == other.runeword;
		}
		bool operator!=(const Fields& other) const { return !(*this == other); }
	};

	Fields Read(const ConditionRows::Rows& item, const ItemSample::Lookup& lookup);

	// Writes the fields that are not as they were.
	void Write(ConditionRows::Rows& item, const Fields& was, const Fields& now);

	// The stats the item has, each as just so much of it: those the sample is given,
	// and not what a condition asks besides, such as a price, a sum of several or what
	// would do in place of the stat before it.
	std::vector<ConditionRows::StatRow> StatsOf(const ConditionRows::Rows& item);

	// What an item can be by what it is made on: none of it for an item the tables
	// do not hold.
	struct Limits {
		bool qualities;				// more than one
		unsigned int plainest;		// the first Quality it drops as
		bool ethereal;
		unsigned int sockets;		// the most

		Limits() : qualities(false), plainest(Normal), ethereal(false), sockets(0) {}
	};
	Limits LimitsOf(const ItemDescription::Base* base);

	// Fields brought within what the item they name can be.
	Fields Within(const Fields& fields, const Limits& limits);

	// Something to be picked by its name: a base, or a unique or a piece of a set,
	// which is its base dropping as that.
	struct Choice {
		std::string name;			// as it is listed
		std::string said;			// what it is, such as "Unique Diadem"
		std::string code;
		unsigned int quality;		// a Quality, Normal for a base
		unsigned int level;			// the least it drops at
		std::string search;			// what typing is matched against, in lower case

		Choice(const std::string& name, const std::string& said, const std::string& code,
			unsigned int quality = Normal, unsigned int level = 0);

		// Whether it is a base, which can be of any quality.
		bool IsBase() const { return quality == Normal; }
	};

	// The choices every word of what is typed is in: the one of just that name first,
	// then those whose names start with it, with it as whole words before part of one,
	// then those with a word in their names that does, and then the rest, each in the
	// order given. No more of them than most, and none for nothing typed.
	std::vector<const Choice*> Find(const std::vector<Choice>& choices, const std::string& typed,
		size_t most);

	// The fields once a choice is picked. A unique or a piece of a set sets the quality,
	// and a level it can drop at. A base leaves the quality, unless that was for
	// something with a name of its own or is plainer than the base drops as.
	Fields Picked(const Fields& fields, const Choice& choice, const Limits& limits);
}
