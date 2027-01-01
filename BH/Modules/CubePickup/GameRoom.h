#pragma once
#include "../../D2Structs.h"

// Where a character has room for an item on the ground, answered from the
// client's copy of the character by the rules the server goes by.
//
// Game loop thread only: the game's own item lists are read.
namespace GameRoom {

// Whether the server finds the item a place by itself when it is picked up with
// the inventory closed: on a stack or in a tome, on the character, in the belt
// or in the inventory. Where it finds none it throws the item back down.
bool Takes(UnitAny* player, UnitAny* item);

// Where in the cube the item fits. False when it does not, when the character
// does not carry the cube in the inventory, and for the cube itself.
bool InCube(UnitAny* player, UnitAny* item, int* column, int* row);

}
