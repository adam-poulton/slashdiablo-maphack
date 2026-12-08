#include "MoveClick.h"

namespace MoveClick {

bool Walks(bool modeOn, unsigned int button, unsigned int* flags) {
	if (!modeOn || button > LeftUp)
		return false;
	*flags &= ~FLAG_STAND_STILL;
	return true;
}

bool TeleportsToCursor(bool enabled, unsigned int button, unsigned int rightSkill) {
	if (!enabled || button < RightDown || button > RightUp)
		return false;
	return rightSkill == SKILL_TELEPORT;
}

}
