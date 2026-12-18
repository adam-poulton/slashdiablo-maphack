#include "doctest.h"
#include "Modules/Maphack/MissileKind.h"

/*
 * Which missile units are no longer missiles.
 *
 * The CollideType of each row is that of the 1.13c missiles.txt.
 */

using namespace MissileKind;

TEST_CASE("what a missile leaves lying is spent") {
	// blood1, blood2, bigblood1, bigblood2 and corpseexplosion once their
	// animation has run, a footprint, and blizzardexplode1.
	CHECK(IsSpent(true, 0));
}

TEST_CASE("a missile that is not dead is not spent") {
	CHECK_FALSE(IsSpent(false, 0));		// corpseexplosion as the corpse bursts, meteorcenter
	CHECK_FALSE(IsSpent(false, 3));		// teeth, bonespear, firewall
}

TEST_CASE("a dead missile that can run into something is not spent") {
	CHECK_FALSE(IsSpent(true, 3));		// erruption crack 1, a vent of a Fissure
	CHECK_FALSE(IsSpent(true, 1));
}
