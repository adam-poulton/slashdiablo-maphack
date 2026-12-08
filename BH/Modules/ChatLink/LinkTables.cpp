#include "LinkTables.h"
#include <stdlib.h>
#include "../../ItemDescription.h"
#include "../../TableReader.h"

using namespace ItemLink;

bool LinkTables::Ready() const {
	return ::Tables::ItemStatCost.size() > 0 && !ItemDescription::AllBases().empty();
}

void LinkTables::Reset() {
	built = false;
	codes.clear();
	shapes.clear();
	stats.clear();
}

void LinkTables::Build() const {
	if (built || !Ready())
		return;

	const std::vector<const ItemDescription::Base*>& bases = ItemDescription::AllBases();
	codes.clear();
	shapes.clear();
	for (size_t i = 0; i < bases.size(); i++) {
		const ItemDescription::Base& base = *bases[i];
		unsigned int shape = 0;
		if (base.defense.Any())
			shape |= ShapeDefense;
		if (base.oneHandDamage.Any())
			shape |= ShapeOneHand;
		if (base.twoHandDamage.Any())
			shape |= ShapeTwoHand;
		if (base.throwDamage.Any())
			shape |= ShapeThrow;
		if (base.durability > 0)
			shape |= ShapeDurability;
		if (base.stackable)
			shape |= ShapeQuantity;
		codes.push_back(base.code);
		shapes.push_back(shape);
	}

	stats.clear();
	Table& cost = ::Tables::ItemStatCost;
	for (int i = 0; i < cost.size(); i++) {
		JSONObject* row = cost.entryAt(i);
		if (!row)
			continue;
		std::string id = row->getString("ID");
		if (id.empty())
			continue;
		int stat = atoi(id.c_str());
		if (stat < 0 || stat >= 511)
			continue;
		if ((int)stats.size() <= stat)
			stats.resize(stat + 1);
		StatSlot& slot = stats[stat];
		slot.known = true;
		slot.width.bits = (unsigned int)atoi(row->getString("Save Bits").c_str());
		slot.width.paramBits = (unsigned int)atoi(row->getString("Save Param Bits").c_str());
		slot.width.add = atoi(row->getString("Save Add").c_str());
	}

	counts[MagicPrefixes] = (unsigned int)::Tables::MagicPrefix.size();
	counts[MagicSuffixes] = (unsigned int)::Tables::MagicSuffix.size();
	counts[RarePrefixes] = (unsigned int)::Tables::RarePrefix.size();
	counts[RareSuffixes] = (unsigned int)::Tables::RareSuffix.size();
	counts[Uniques] = (unsigned int)::Tables::UniqueItems.size();
	counts[SetItems] = (unsigned int)::Tables::SetItems.size();
	counts[Runewords] = (unsigned int)::Tables::Runewords.size();
	built = true;
}

unsigned int LinkTables::BaseCount() const {
	Build();
	return (unsigned int)codes.size();
}

unsigned int LinkTables::Shape(unsigned int base) const {
	Build();
	return base < shapes.size() ? shapes[base] : 0;
}

unsigned int LinkTables::NameCount(NameTable table) const {
	Build();
	return (built && table < NameTableCount) ? counts[table] : 0;
}

bool LinkTables::Widths(unsigned int stat, StatWidth& width) const {
	Build();
	if (stat >= stats.size() || !stats[stat].known)
		return false;
	width = stats[stat].width;
	return true;
}

std::string LinkTables::BaseCode(unsigned int base) const {
	Build();
	return base < codes.size() ? codes[base] : "";
}

int LinkTables::BaseIndex(const std::string& code) const {
	Build();
	for (size_t i = 0; i < codes.size(); i++) {
		if (codes[i] == code)
			return (int)i;
	}
	return -1;
}
