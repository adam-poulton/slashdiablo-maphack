#pragma once
#include <string>
#include <vector>

/*
 * The common things a condition asks, as the rows of a form.
 *
 * Most rules ask a handful of the same things: which items, of what quality,
 * ethereal or not, with how many sockets, of what level. Those are read out of
 * a condition into rows that can be set without writing any of the filter's
 * grammar, and whatever else the condition asks is kept beside them as text, to
 * be asked as well.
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

	enum Ethereal {
		EitherWay,
		IsEthereal,
		NotEthereal,
		EtherealCount
	};

	const int NoBound = -1;

	struct Rows {
		// Item codes and the filter's words for kinds of item, with spaces
		// between them. An item has to be any one of them.
		std::string items;
		unsigned int quality;		// a Quality
		unsigned int ethereal;		// an Ethereal
		int minSockets, maxSockets;	// NoBound for none
		int minLevel, maxLevel;		// the item's level
		// Whatever else is asked, in the filter's grammar.
		std::string more;

		Rows() : quality(AnyQuality), ethereal(EitherWay), minSockets(NoBound),
			maxSockets(NoBound), minLevel(NoBound), maxLevel(NoBound) {}

		bool operator==(const Rows& other) const {
			return items == other.items && quality == other.quality &&
				ethereal == other.ethereal && minSockets == other.minSockets &&
				maxSockets == other.maxSockets && minLevel == other.minLevel &&
				maxLevel == other.maxLevel && more == other.more;
		}
		bool operator!=(const Rows& other) const { return !(*this == other); }
	};

	// The rows a condition fills. Each row takes the first thing the condition
	// asks that it can hold, and the rest is left as text. A condition that
	// cannot be read is all left as text.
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

	const char* QualityLabel(unsigned int quality);		// as it is offered
	const char* EtherealLabel(unsigned int ethereal);
}
