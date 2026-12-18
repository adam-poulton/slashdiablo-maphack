#include "MissileKind.h"

namespace MissileKind {
	bool IsSpent(bool dead, unsigned int collideType) {
		return dead && collideType == 0;
	}
}
