#pragma once
#include <string>
#include <vector>
#include "ItemLink.h"
#include "../../Constants.h"
#include "../../Drawing/Molecules/Tooltiphook/TooltipLine.h"

class LinkTables;

/*
 * What a link reads as: the name chat shows between its brackets, the colour
 * it is drawn in, and the tooltip under the cursor.
 *
 * The words are the game's own, out of its string tables, laid out the way the
 * game lays out an item's tooltip: names, the numbers the link carries,
 * requirements, the blue stat lines, then what the item is made of. A set
 * piece lists its set and the set's bonuses from the tables, which is all a
 * link of one piece can say about the rest.
 *
 * Pure: reads only the tables, so the tests describe links with no game.
 */
namespace LinkDescribe {

	// The name between the brackets: the item's first line, as the game names
	// the item.
	std::string Name(const ItemLink::Link& link, const LinkTables& tables);

	// The colour the game draws that name in.
	TextColor Color(const ItemLink::Link& link);

	std::vector<Drawing::TooltipLine> Tooltip(const ItemLink::Link& link,
		const LinkTables& tables);

	// The stat ids the game describes, in the order it describes them (see
	// StatOrder), from ItemStatCost.txt as loaded.
	std::vector<unsigned int> StatWalk();
}
