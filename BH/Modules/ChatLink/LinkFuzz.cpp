#include "LinkFuzz.h"
#include <climits>
#include <random>
#include "ItemLink.h"
#include "LinkDescribe.h"
#include "LinkTables.h"

namespace LinkFuzz {

namespace {

// The ends of the range and the values around them, which are where an
// unchecked index or sum goes wrong first.
const unsigned int Edges[] = {
	0, 1, 2, 7, 8, 0xFF, 0x100, 0xFFFF, 0x10000, 0x7FFFFFFF, 0x80000000,
	0xFFFFFFFE, 0xFFFFFFFF,
};

unsigned int Any(std::mt19937& random) {
	if (random() % 3 == 0)
		return Edges[random() % (sizeof(Edges) / sizeof(Edges[0]))];
	return (unsigned int)random();
}

}	// namespace

Report Run(const LinkTables& tables, const std::vector<unsigned int>& stats,
		unsigned int seed, unsigned int rounds) {
	Report report;
	std::mt19937 random(seed);
	for (unsigned int quality = 0; quality <= 9; quality++) {
		for (unsigned int round = 0; round < rounds; round++) {
			ItemLink::Link link;
			link.base = (random() % 4 == 0) ? Any(random) :
				(tables.BaseCount() ? (unsigned int)(random() % tables.BaseCount()) : 0);
			link.quality = quality;
			link.level = Any(random);
			link.requiredLevel = Any(random);
			link.identified = random() % 8 != 0;
			link.ethereal = random() % 2 == 0;
			link.sockets = Any(random);
			link.runeword = random() % 4 == 0;
			link.runewordRow = Any(random);
			link.prefix = Any(random);
			link.suffix = Any(random);
			link.row = Any(random);
			if (random() % 4 == 0)
				link.personalName = std::string(random() % 40, 'x');
			link.defense = Any(random);
			for (int hand = 0; hand < 3; hand++) {
				link.damage[hand][0] = Any(random);
				link.damage[hand][1] = Any(random);
			}
			link.durability = Any(random);
			link.maxDurability = Any(random);
			link.quantity = Any(random);
			for (size_t i = 0; i < stats.size(); i++) {
				ItemLink::Stat stat;
				stat.stat = stats[i];
				stat.param = Any(random);
				stat.value = (int)Any(random);
				link.stats.push_back(stat);
			}

			std::string name = LinkDescribe::Name(link, tables);
			LinkDescribe::Color(link);
			std::vector<Drawing::TooltipLine> lines = LinkDescribe::Tooltip(link, tables);

			report.links++;
			if (name.length() > report.longestName)
				report.longestName = name.length();
			if (name.length() > MaxName)
				report.failures.push_back("name of " + std::to_string(name.length()));
			for (size_t i = 0; i < lines.size(); i++) {
				report.lines++;
				size_t length = lines[i].text.length();
				if (length > report.longestLine)
					report.longestLine = length;
				if (length > MaxLine)
					report.failures.push_back("line of " + std::to_string(length) + ": " +
						lines[i].text.substr(0, 80));
			}
		}
	}
	return report;
}

}
