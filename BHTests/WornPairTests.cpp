#include "doctest.h"
#include "Modules/CubePickup/WornPair.h"

/*
 * Which two items the game wears together, which decides whether it puts a
 * picked up item in an empty hand or on a bare finger by itself.
 */

using WornPair::GoTogether;
using WornPair::Item;

static Item Weapon(bool twoHanded, bool dualWielded) {
	Item item = {};
	item.weapon = true;
	item.twoHanded = twoHanded;
	item.dualWielded = dualWielded;
	return item;
}

static Item Shield() {
	Item item = {};
	item.shield = true;
	return item;
}

static Item Ring() {
	Item item = {};
	item.ring = true;
	return item;
}

static Item Bow() {
	Item item = Weapon(true, false);
	item.bow = true;
	return item;
}

static Item Crossbow() {
	Item item = Weapon(true, false);
	item.crossbow = true;
	return item;
}

static Item Arrows() {
	Item item = {};
	item.bowQuiver = true;
	return item;
}

static Item Bolts() {
	Item item = {};
	item.crossbowQuiver = true;
	return item;
}

// The order the two are asked in is which slot each is in, and changes nothing.
static bool Pair(const Item& a, const Item& b) {
	CHECK(GoTogether(a, b) == GoTogether(b, a));
	return GoTogether(a, b);
}

TEST_CASE("a shield goes with a one-handed weapon only") {
	CHECK(Pair(Weapon(false, false), Shield()));
	CHECK_FALSE(Pair(Weapon(true, false), Shield()));
	CHECK_FALSE(Pair(Shield(), Shield()));
}

TEST_CASE("two weapons go together only for a character that can hold both") {
	CHECK(Pair(Weapon(false, true), Weapon(false, true)));
	CHECK_FALSE(Pair(Weapon(false, false), Weapon(false, false)));
	CHECK_FALSE(Pair(Weapon(false, true), Weapon(false, false)));
	CHECK_FALSE(Pair(Weapon(true, true), Weapon(false, true)));
}

TEST_CASE("a quiver goes with the weapon that shoots it") {
	CHECK(Pair(Bow(), Arrows()));
	CHECK(Pair(Crossbow(), Bolts()));
	CHECK_FALSE(Pair(Bow(), Bolts()));
	CHECK_FALSE(Pair(Crossbow(), Arrows()));
	CHECK_FALSE(Pair(Weapon(false, false), Arrows()));
	CHECK_FALSE(Pair(Bow(), Shield()));
}

TEST_CASE("rings go together, and with nothing else") {
	CHECK(Pair(Ring(), Ring()));
	CHECK_FALSE(Pair(Ring(), Shield()));
	CHECK_FALSE(Pair(Ring(), Weapon(false, true)));
}
