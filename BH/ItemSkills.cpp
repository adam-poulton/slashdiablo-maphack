#include "ItemSkills.h"

namespace ItemSkills {

bool Kept(Grant lost, int points, int otherLevel, bool skillOfPlayersClass) {
	if (points > 0)
		return true;
	if (otherLevel <= 0)
		return false;
	return lost == Grant::ClassSkill || skillOfPlayersClass;
}

}
