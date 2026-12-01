#include "TooltipStatRange.h"

namespace TooltipStatRange {

bool Holds(const StatSource& source, unsigned stat, unsigned sub) {
	for (const StatEntry& entry : source) {
		if (entry.stat == stat && entry.sub == sub)
			return true;
	}
	return false;
}

int Value(const StatSource& source, unsigned stat, unsigned sub) {
	int total = 0;
	for (const StatEntry& entry : source) {
		if (entry.stat == stat && entry.sub == sub)
			total += entry.value;
	}
	return total;
}

Range Shown(Range rolled, const std::vector<StatSource>& fixed, unsigned stat,
		unsigned sub) {
	int extra = 0;
	for (const StatSource& source : fixed)
		extra += Value(source, stat, sub);
	return { rolled.low + extra, rolled.high + extra };
}

Range AtLevel(Range range, int level) {
	return { level * range.low >> 3, level * range.high >> 3 };
}

}
