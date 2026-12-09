#pragma once

// Which kind of shrine an object on the map is, one for each thing a shrine can
// do.
//
// Pure, so it can be tested without the game. What it is told about an object is
// read off the unit and its row of objects.txt by the caller.
namespace ShrineKind {
	// In the order of shrines.txt, which is the order they are offered in.
	enum Kind {
		Refilling,
		Health,
		Mana,
		Armor,
		Combat,
		ResistFire,
		ResistCold,
		ResistLightning,
		ResistPoison,
		Skill,
		ManaRecharge,
		Stamina,
		Experience,
		Portal,
		Gem,
		Fire,
		Monster,
		Exploding,
		Poison,
		KindCount,
		NotMarked = KindCount
	};

	// objects.txt OperateFn of every shrine. A well is not one: it is OperateFn 22.
	const unsigned int OperateShrine = 2;

	// The kind of shrine the object is, NotMarked for anything else. interact is
	// ObjectData::Type as the server sent it, which for a shrine is the row of
	// shrines.txt rolled for it (InitFn 1, D2Game 0x2EF90).
	//
	// That function never leaves rows 4, 5 and 16 standing, the two exchange
	// shrines and the Shrine of Enirhs: it makes them rows 2, 3 and 18. They have
	// no kind, and neither has row 0, which is no shrine.
	Kind Classify(unsigned int operateFn, unsigned int interact);
}
