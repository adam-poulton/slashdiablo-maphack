#pragma once
#include <set>

// The way of items from the ground into the Horadric Cube.
//
// The server puts an item in the cube only from the cursor, so a pickup for the
// cube is two requests: the item to the cursor, then the cursor to the cube.
// Between the two the character walks to the item, which can take any time, be
// given up for another click, or end with the inventory opened on the way. A
// second item can be asked for before the first has come, and either can be the
// one that does, so every item asked for is known until it has been seen to.
//
// Items are known by unit id, and 0 is no item. Times are GetTickCount()
// milliseconds, compared by difference, so a wrap changes nothing.
namespace PickupFlow {

// How long the server has to take an item off the cursor once it was asked to,
// in milliseconds, before the item is dropped instead of left there.
const unsigned int PLACE_TIMEOUT = 1000;

enum class Step {
	None,
	PutInCube,
	Drop
};

class Flow {
	public:
		Flow();

		// The client asks for an item on the ground, for the cube or not. What was
		// asked of the same item before no longer counts.
		void Asked(unsigned int itemId, bool forCube);

		// What to do with the item on the cursor, asked once a game loop. A step is
		// given once.
		//
		// An open inventory ends an item's way and leaves it on the cursor, where
		// the game puts what is picked up with the inventory open.
		Step Observe(unsigned int cursorItemId, bool inventoryOpen, bool roomInCube,
			unsigned int now);

		// Whether the item on the cursor is one Observe() has a step for, which is
		// when the room in the cube matters.
		bool Awaits(unsigned int cursorItemId) const;

		// Whether any item is on its way, so Observe() has anything to do.
		bool Active() const;

		void Reset();

	private:
		// Asked for, and not yet seen on the cursor.
		std::set<unsigned int> fetching;

		// On its way from the cursor to the cube, or 0, and since when.
		unsigned int placing;
		unsigned int placedAt;
};

}
