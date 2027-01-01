#include "PickupFlow.h"

namespace PickupFlow {

Flow::Flow() : placing(0), placedAt(0) {}

void Flow::Asked(unsigned int itemId, bool forCube) {
	if (itemId == 0)
		return;
	if (placing == itemId)
		placing = 0;
	if (forCube)
		fetching.insert(itemId);
	else
		fetching.erase(itemId);
}

Step Flow::Observe(unsigned int cursorItemId, bool inventoryOpen, bool roomInCube,
		unsigned int now) {
	if (placing != 0) {
		if (cursorItemId != placing || inventoryOpen) {
			placing = 0;
		} else if (now - placedAt >= PLACE_TIMEOUT) {
			placing = 0;
			return Step::Drop;
		}
	}

	if (!Awaits(cursorItemId))
		return Step::None;
	fetching.erase(cursorItemId);
	if (inventoryOpen)
		return Step::None;
	if (!roomInCube)
		return Step::Drop;
	placing = cursorItemId;
	placedAt = now;
	return Step::PutInCube;
}

bool Flow::Awaits(unsigned int cursorItemId) const {
	return fetching.count(cursorItemId) != 0;
}

bool Flow::Active() const {
	return placing != 0 || !fetching.empty();
}

void Flow::Reset() {
	fetching.clear();
	placing = 0;
	placedAt = 0;
}

}
