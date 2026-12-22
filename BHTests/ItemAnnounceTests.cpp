#include "doctest.h"
#include "Modules/Item/ItemAnnounce.h"

using namespace ItemAnnounce;

TEST_CASE("every choice of what to announce has a name") {
	CHECK(Names().size() == NewAndNearby + 1);
}

TEST_CASE("an item lying there already is announced only where nearby items are") {
	CHECK_FALSE(Announces(Nothing, true));
	CHECK_FALSE(Announces(Nothing, false));
	CHECK(Announces(NewDrops, true));
	CHECK_FALSE(Announces(NewDrops, false));
	CHECK(Announces(NewAndNearby, true));
	CHECK(Announces(NewAndNearby, false));
}

TEST_CASE("the switches of an older settings file say what is announced") {
	CHECK(FromSwitches(false, false, false) == Nothing);
	CHECK(FromSwitches(true, false, false) == NewDrops);
	CHECK(FromSwitches(false, false, true) == NewDrops);
	CHECK(FromSwitches(false, true, false) == NewAndNearby);
	CHECK(FromSwitches(true, true, true) == NewAndNearby);
}
