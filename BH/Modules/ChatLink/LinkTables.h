#pragma once
#include <string>
#include <vector>
#include "ItemLink.h"

/*
 * ItemLink's tables answered from the game's own, as BH reads them out of the
 * archives in a game and out of the fixtures in the tests.
 *
 * A base is its place in ItemDescription::AllBases(), and a name id the row of
 * the table it names. The answers are worked out once, on the first question
 * asked after the tables have loaded.
 */
class LinkTables : public ItemLink::Tables {
public:
	LinkTables() : built(false) {}

	unsigned int BaseCount() const override;
	unsigned int Shape(unsigned int base) const override;
	unsigned int NameCount(ItemLink::NameTable table) const override;
	bool Widths(unsigned int stat, ItemLink::StatWidth& width) const override;

	// The code of a base, or empty for one past the tables.
	std::string BaseCode(unsigned int base) const;
	// The base a code names, or -1.
	int BaseIndex(const std::string& code) const;

	// Whether the tables are in, which nothing here can answer without.
	bool Ready() const;

	// Forgets what was worked out, for tables read again.
	void Reset();

private:
	struct StatSlot {
		bool known;
		ItemLink::StatWidth width;
		StatSlot() : known(false) {}
	};

	mutable bool built;
	mutable std::vector<std::string> codes;
	mutable std::vector<unsigned int> shapes;
	mutable std::vector<StatSlot> stats;
	mutable unsigned int counts[ItemLink::NameTableCount];

	void Build() const;
};
