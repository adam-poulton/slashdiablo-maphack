#include "ShrineKind.h"

namespace ShrineKind {
	// By row of shrines.txt.
	static const Kind KindOfRow[] = {
		NotMarked,			// 0, none
		Refilling,
		Health,
		Mana,
		NotMarked,			// 4, health exchange
		NotMarked,			// 5, mana exchange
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
		NotMarked,			// 16, Enirhs
		Portal,
		Gem,
		Fire,
		Monster,
		Exploding,
		Poison,
	};

	Kind Classify(unsigned int operateFn, unsigned int interact) {
		if (operateFn != OperateShrine)
			return NotMarked;
		if (interact >= sizeof(KindOfRow) / sizeof(KindOfRow[0]))
			return NotMarked;
		return KindOfRow[interact];
	}
}
