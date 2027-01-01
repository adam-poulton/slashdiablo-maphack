#pragma once

// Which two items the game wears together, in the two hands or on the two ring
// fingers. The rules are the server's (D2Game 1.13c, 0xD1950), which it asks
// before it puts a picked up item in the empty one of a pair of slots.
namespace WornPair {

// What of an item decides what goes beside it.
struct Item {
	bool bow, crossbow;
	bool bowQuiver, crossbowQuiver;
	bool shield;
	bool weapon;
	bool twoHanded;
	bool dualWielded;	// the character can hold two of its kind at once
	bool ring;
};

bool GoTogether(const Item& a, const Item& b);

}
