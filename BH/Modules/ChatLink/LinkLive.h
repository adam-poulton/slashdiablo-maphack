#pragma once
#include "ItemLink.h"

struct UnitAny;
class LinkTables;

/*
 * A link read off an item the client holds.
 *
 * The numbers are the ones the game's own tooltip prints, read as the item's
 * stats: the percentage stats reach their base stat through ItemStatCost's op
 * 13, so the totals already carry them. The stat list is the item's own magic
 * list, its runeword list and the magic lists of what is socketed in it, added
 * up by stat and sub index, keeping only what a tooltip line is made from.
 *
 * Reads game memory, so it is called on the game loop.
 */
namespace LinkLive {

	// False for an item the tables do not carry, or one whose link could not be
	// written.
	bool Read(UnitAny* item, const LinkTables& tables, ItemLink::Link& link);

	// The magic affix row an item's raw affix id names, plus one, or 0 for none.
	// Prefixes and suffixes share one numbering in the game's data.
	unsigned int MagicPrefixRow(unsigned int id);
	unsigned int MagicSuffixRow(unsigned int id);
}
