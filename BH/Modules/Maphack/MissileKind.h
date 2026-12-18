#pragma once

// Which missile units are no longer missiles.
//
// The client marks a missile dead (UNITFLAG_DEAD) when it is only there to be
// drawn, and a dead missile can stay in its room long after. Blood (pCltDoFunc 2,
// D2Client 0xB3060) and a bursting corpse (pCltDoFunc 11, D2Client 0xB2DC0) are
// marked dead when their animation has run and are left lying as the stain on
// the ground. A footprint, and the burst a missile makes where it lands
// (pCltHitFunc 19, D2Client 0xB1080), are made dead.
//
// Pure, so it can be tested without the game. What it is told about a missile is
// read off the unit and its row of missiles.txt by the caller.
namespace MissileKind {
	// Whether the missile is spent: dead, and of a kind that runs into nothing.
	//
	// Dead alone is not enough. The vents of a Fissure are made dead as well
	// (pCltDoFunc 48, D2Client 0xB75C0) and burn for as long as they stand: their
	// row has a CollideType, which no row of what is left lying has.
	//
	// dead is UNITFLAG_DEAD on the unit, collideType the CollideType of its row.
	bool IsSpent(bool dead, unsigned int collideType);
}
