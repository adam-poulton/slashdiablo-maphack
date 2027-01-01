#include "doctest.h"
#include "Modules/CubePickup/PickupFlow.h"

/*
 * The way of items from the ground into the Horadric Cube.
 *
 * An item goes to the cursor and from there to the cube. It must never be left
 * on the cursor with the inventory closed, never be taken off it with the
 * inventory open, and no item that was not asked for may be put in the cube.
 */

using PickupFlow::Flow;
using PickupFlow::Step;
using PickupFlow::PLACE_TIMEOUT;

static const unsigned int RING = 41, AMULET = 42;

TEST_CASE("an item for the cube goes in it once it is on the cursor") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Active());
	CHECK(flow.Observe(0, false, true, 1000) == Step::None);
	CHECK(flow.Observe(0, false, true, 9000) == Step::None);	// still walking to it
	CHECK(flow.Observe(RING, false, true, 9040) == Step::PutInCube);
	CHECK(flow.Observe(RING, false, true, 9080) == Step::None);	// asked for once
	CHECK(flow.Observe(0, false, true, 9120) == Step::None);
	CHECK_FALSE(flow.Active());
}

TEST_CASE("an item not for the cube is left alone") {
	Flow flow;
	flow.Asked(RING, false);
	CHECK_FALSE(flow.Active());
	CHECK(flow.Observe(RING, false, true, 1000) == Step::None);
}

TEST_CASE("an item given up for another leaves the other its place") {
	Flow flow;
	flow.Asked(RING, true);
	flow.Asked(AMULET, true);
	CHECK(flow.Observe(AMULET, false, true, 1000) == Step::PutInCube);
	CHECK(flow.Observe(0, false, true, 1040) == Step::None);
}

TEST_CASE("an item that comes after another was asked for still goes in the cube") {
	Flow flow;
	flow.Asked(RING, true);
	flow.Asked(AMULET, true);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::PutInCube);
	CHECK(flow.Observe(0, false, true, 1040) == Step::None);
	CHECK(flow.Observe(AMULET, false, true, 1080) == Step::PutInCube);
	CHECK(flow.Observe(0, false, true, 1120) == Step::None);
	CHECK_FALSE(flow.Active());
}

TEST_CASE("an item goes in the cube when another not for it was asked for since") {
	Flow flow;
	flow.Asked(RING, true);
	flow.Asked(AMULET, false);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::PutInCube);
}

TEST_CASE("asking for another item does not end the wait for the server") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::PutInCube);
	flow.Asked(AMULET, true);
	CHECK(flow.Observe(RING, false, true, 1040) == Step::None);
	CHECK(flow.Observe(RING, false, true, 1000 + PLACE_TIMEOUT) == Step::Drop);
}

TEST_CASE("the next item can come without the cursor being seen empty") {
	Flow flow;
	flow.Asked(RING, true);
	flow.Asked(AMULET, true);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::PutInCube);
	CHECK(flow.Observe(AMULET, false, true, 1040) == Step::PutInCube);
	CHECK(flow.Observe(AMULET, false, true, 1040 + PLACE_TIMEOUT - 1) == Step::None);
	CHECK(flow.Observe(AMULET, false, true, 1040 + PLACE_TIMEOUT) == Step::Drop);
}

TEST_CASE("only an item asked for is awaited, and until it has come") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Awaits(RING));
	CHECK_FALSE(flow.Awaits(AMULET));
	CHECK_FALSE(flow.Awaits(0));
	CHECK(flow.Observe(AMULET, false, true, 1000) == Step::None);
	CHECK(flow.Observe(RING, false, true, 1040) == Step::PutInCube);
	CHECK_FALSE(flow.Awaits(RING));
}

TEST_CASE("asking for the same item with the inventory open leaves it on the cursor") {
	Flow flow;
	flow.Asked(RING, true);
	flow.Asked(RING, false);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::None);
}

TEST_CASE("an item is left on the cursor when the inventory was opened on the way") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(0, true, true, 1000) == Step::None);
	CHECK(flow.Observe(RING, true, true, 1040) == Step::None);
	CHECK_FALSE(flow.Active());
	// Closing the inventory again does not take it off the cursor.
	CHECK(flow.Observe(RING, false, true, 1080) == Step::None);
}

TEST_CASE("the inventory opened and closed again on the way changes nothing") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(0, true, true, 1000) == Step::None);
	CHECK(flow.Observe(RING, false, true, 1040) == Step::PutInCube);
}

TEST_CASE("an item is dropped when the cube has no room left for it") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(RING, false, false, 1000) == Step::Drop);
	CHECK_FALSE(flow.Active());
	CHECK(flow.Observe(RING, false, false, 1040) == Step::None);	// dropped once
}

TEST_CASE("an item the server does not take off the cursor is dropped") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::PutInCube);
	CHECK(flow.Observe(RING, false, true, 1000 + PLACE_TIMEOUT - 1) == Step::None);
	CHECK(flow.Observe(RING, false, true, 1000 + PLACE_TIMEOUT) == Step::Drop);
	CHECK_FALSE(flow.Active());
}

TEST_CASE("an item waiting for the server stays when the inventory is opened") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(RING, false, true, 1000) == Step::PutInCube);
	CHECK(flow.Observe(RING, true, true, 1040) == Step::None);
	CHECK(flow.Observe(RING, false, true, 1000 + PLACE_TIMEOUT) == Step::None);
}

TEST_CASE("the wait for the server counts across the tick count wrapping") {
	Flow flow;
	flow.Asked(RING, true);
	CHECK(flow.Observe(RING, false, true, 0xFFFFFFF0u) == Step::PutInCube);
	CHECK(flow.Observe(RING, false, true, 0x00000010u) == Step::None);
	CHECK(flow.Observe(RING, false, true, 0xFFFFFFF0u + PLACE_TIMEOUT) == Step::Drop);
}

TEST_CASE("a reset forgets the item") {
	Flow flow;
	flow.Asked(RING, true);
	flow.Reset();
	CHECK_FALSE(flow.Active());
	CHECK(flow.Observe(RING, false, true, 1000) == Step::None);
}

TEST_CASE("an empty cursor is never taken for the item") {
	Flow flow;
	flow.Asked(0, true);
	CHECK_FALSE(flow.Active());
	CHECK(flow.Observe(0, false, true, 1000) == Step::None);
}
