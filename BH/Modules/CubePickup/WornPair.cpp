#include "WornPair.h"

namespace WornPair {

static bool OneHanded(const Item& item) {
	return item.weapon && !item.twoHanded;
}

static bool GoesBeside(const Item& a, const Item& b) {
	return (a.bow && b.bowQuiver) ||
		(a.crossbow && b.crossbowQuiver) ||
		(OneHanded(a) && b.shield);
}

bool GoTogether(const Item& a, const Item& b) {
	return GoesBeside(a, b) || GoesBeside(b, a) ||
		(OneHanded(a) && OneHanded(b) && a.dualWielded && b.dualWielded) ||
		(a.ring && b.ring);
}

}
