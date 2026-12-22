#include "ItemBases.h"

namespace {
	unsigned int Packed(const char* code) {
		return (unsigned char)code[0] | (unsigned char)code[1] << 8 |
			(unsigned char)code[2] << 16;
	}
}

ItemBases::ItemBases(const std::map<std::string, ItemAttributes*>& rows) {
	for (const std::pair<const std::string, ItemAttributes*>& row : rows) {
		// An item carries three letters of its code, so a longer one could not be
		// told from another that starts the same.
		if (bases.size() == Most || row.first.length() > 3 || !row.second)
			continue;
		Base base = {};
		std::copy(row.first.begin(), row.first.end(), base.code);
		base.row = row.second;
		places[Packed(base.code)] = Count();
		every.set(Count());
		bases.push_back(base);
	}
}

ItemBases::Set ItemBases::Called(const char* code) const {
	Set named;
	std::unordered_map<unsigned int, unsigned int>::const_iterator found =
		places.find(Packed(code));
	if (found != places.end())
		named.set(found->second);
	return named;
}

unsigned int ItemBases::Of(const ItemFacts& facts) const {
	std::unordered_map<unsigned int, unsigned int>::const_iterator found =
		places.find(Packed(facts.code));
	if (found == places.end() || bases[found->second].row != facts.attrs)
		return None;
	return found->second;
}
