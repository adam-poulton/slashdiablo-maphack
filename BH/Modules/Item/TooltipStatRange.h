#pragma once
#include <vector>
#include "ItemFacts.h"

/*
 * The range printed beside a stat line in an item's tooltip.
 *
 * The game prints one line per stat, summed over every stat list the item
 * carries: its own, its runeword's and each socketed item's (D2Client 1.13c,
 * 0x55B20). Only one of those lists rolled the stat from a range in the tables;
 * the rest gave it a fixed amount, which the printed range has to include.
 *
 * Nothing here touches the game.
 */
namespace TooltipStatRange {

struct Range {
	int low;
	int high;
};

// The stats one of the item's stat lists holds.
typedef std::vector<StatEntry> StatSource;

// Whether the source gives the stat anything. A line whose stat the rolled
// source does not hold came wholly from the others, so it has no range.
bool Holds(const StatSource& source, unsigned stat, unsigned sub);

// What a source gives the stat, or 0 where it holds none.
int Value(const StatSource& source, unsigned stat, unsigned sub);

// The range a line can show, where `rolled` is the range of the source the
// item rolled the stat from and `fixed` are all its other sources.
Range Shown(Range rolled, const std::vector<StatSource>& fixed, unsigned stat,
	unsigned sub);

// A per-level stat at the character's level. Such a stat is kept in eighths of
// a point per level, and the game drops the fraction.
Range AtLevel(Range range, int level);

// The parameter a table record's property gives the stat it sets, from the
// property's function (Properties.txt funcN), the record's parameter and the
// property's own value (valN), as D2Common's property functions work it out
// (1.13c, the table at 0x9B0C8). False where the function rolls the parameter
// itself, as a random skill (12) or class (36) does: the record's range is
// then which one it lands on, not how much it gives.
bool StatParam(int func, int par, int val, int& param);

}
