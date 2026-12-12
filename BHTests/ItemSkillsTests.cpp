#include "doctest.h"
#include "ItemSkills.h"

/*
 * Whether a skill an item stat gave the player stays when that stat falls to
 * nothing for it.
 *
 * Points in the skill always keep it. Otherwise only the other stat can: an
 * oskill gives the skill to any class, "+N to a skill" only to the skill's own.
 */

using ItemSkills::Grant;
using ItemSkills::Kept;

TEST_CASE("a skill with points in it is kept") {
	CHECK(Kept(Grant::Oskill, 1, 0, false));
	CHECK(Kept(Grant::ClassSkill, 20, 0, true));
}

TEST_CASE("a skill nothing else gives is dropped") {
	CHECK_FALSE(Kept(Grant::Oskill, 0, 0, true));
	CHECK_FALSE(Kept(Grant::ClassSkill, 0, 0, true));
	CHECK_FALSE(Kept(Grant::ClassSkill, 0, 0, false));
}

TEST_CASE("an oskill still worn keeps the skill once +N to it comes off") {
	// A Necromancer in Enigma taking off an orb with +1 to Teleport.
	CHECK(Kept(Grant::ClassSkill, 0, 1, false));
	// A Sorceress with no points in Teleport, the same way.
	CHECK(Kept(Grant::ClassSkill, 0, 1, true));
}

TEST_CASE("+N to a skill still worn keeps it once the oskill comes off, for its own class only") {
	// A Sorceress with no points in Teleport and an orb with +1 to it, taking off Enigma.
	CHECK(Kept(Grant::Oskill, 0, 1, true));
	// A Necromancer, whom the orb never gave Teleport.
	CHECK_FALSE(Kept(Grant::Oskill, 0, 1, false));
}
