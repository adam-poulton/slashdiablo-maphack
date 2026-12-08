#pragma once

// A click on the game world, as D2Client 1.13c's click function (0x1BF20) is
// told of it, and what movement mode makes of one.
//
// The function is handed which button and what it did, where, and how the click
// is modified. It then asks for the unit under the cursor, and what it finds
// changes the click twice over.
//
// A left click with a unit attacks it, talks to it, opens it or picks it up.
// With none, and without the flag Shift sets, it walks to where the click landed
// whatever skill is on the button (0x1B8B1). So a left click told of no unit and
// no Shift is a walk and nothing else, which is the click the game makes on
// empty ground.
//
// An object or an item under the cursor also gives its own place in for the
// cursor's (0x1BFBF), for either button. A skill cast at the ground is then
// aimed at the tile the object stands on: Teleport held down with a chest or a
// shrine under the cursor is aimed at the chest, not past it. Told of no unit,
// the click keeps the cursor's place.
//
// Nothing here touches the game: the MovementMode module reads the click, hands
// it in and carries out what it is told to.
namespace MoveClick {

// Which button, and whether it went down, is still held or came up.
enum Button {
	LeftDown = 0,
	LeftHeld = 1,
	LeftUp = 2,
	RightDown = 3,
	RightHeld = 4,
	RightUp = 5,
};

// How the click is modified.
const unsigned int FLAG_STAND_STILL = 0x4;	// Shift: use the skill without walking
const unsigned int FLAG_RUN = 0x8;

// Skills by their row in Skills.txt, and what stands for no skill at all.
const unsigned int SKILL_TELEPORT = 54;
const unsigned int NO_SKILL = 0xFFFFFFFF;

// Whether a click of the left button is to find nothing under the cursor,
// having taken out of its flags what would keep the player where they stand.
// Only while the mode is on.
bool Walks(bool modeOn, unsigned int button, unsigned int* flags);

// Whether a click of the right button is to find nothing under the cursor:
// while teleporting is to go where the cursor is, and Teleport is the skill on
// that button. Any other skill there keeps its target.
bool TeleportsToCursor(bool enabled, unsigned int button, unsigned int rightSkill);

}
