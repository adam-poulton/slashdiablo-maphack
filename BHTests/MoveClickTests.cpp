#include "doctest.h"
#include "Modules/MovementMode/MoveClick.h"

/*
 * What movement mode makes of a click on the game world.
 *
 * A left click that finds nothing under the cursor and is not held in place by
 * Shift is a walk to where it landed. While the mode is on, every left click is
 * made into that one; the right button, and every click while the mode is off,
 * is left exactly as the game was handed it.
 *
 * A right click that finds nothing under the cursor casts its skill where the
 * cursor is. Where teleporting is set to, that is every right click with
 * Teleport on the button, and no other.
 */

using namespace MoveClick;

static const unsigned int LEFT[] = { LeftDown, LeftHeld, LeftUp };
static const unsigned int RIGHT[] = { RightDown, RightHeld, RightUp };

TEST_CASE("a left click walks while the mode is on") {
	for (unsigned int button : LEFT) {
		unsigned int flags = 0;
		CHECK(Walks(true, button, &flags));
	}
}

TEST_CASE("a walk is not held in place by Shift") {
	for (unsigned int button : LEFT) {
		unsigned int flags = FLAG_STAND_STILL;
		CHECK(Walks(true, button, &flags));
		CHECK(flags == 0);
	}
}

TEST_CASE("a walk keeps whether the player runs") {
	unsigned int flags = FLAG_RUN | FLAG_STAND_STILL;
	CHECK(Walks(true, LeftDown, &flags));
	CHECK(flags == FLAG_RUN);
}

TEST_CASE("the right button keeps its target and its flags") {
	for (unsigned int button : RIGHT) {
		unsigned int flags = FLAG_RUN | FLAG_STAND_STILL;
		CHECK_FALSE(Walks(true, button, &flags));
		CHECK(flags == (FLAG_RUN | FLAG_STAND_STILL));
	}
}

TEST_CASE("nothing changes while the mode is off") {
	for (unsigned int button : LEFT) {
		unsigned int flags = FLAG_RUN | FLAG_STAND_STILL;
		CHECK_FALSE(Walks(false, button, &flags));
		CHECK(flags == (FLAG_RUN | FLAG_STAND_STILL));
	}
}

TEST_CASE("a button the game does not know is left alone") {
	unsigned int flags = FLAG_STAND_STILL;
	CHECK_FALSE(Walks(true, 6, &flags));
	CHECK(flags == FLAG_STAND_STILL);
	CHECK_FALSE(TeleportsToCursor(true, 6, SKILL_TELEPORT));
}

TEST_CASE("Teleport on the right button goes to the cursor") {
	for (unsigned int button : RIGHT)
		CHECK(TeleportsToCursor(true, button, SKILL_TELEPORT));
}

TEST_CASE("any other skill on the right button keeps its target") {
	static const unsigned int FIRE_BALL = 47;
	static const unsigned int TELEKINESIS = 43;
	for (unsigned int button : RIGHT) {
		CHECK_FALSE(TeleportsToCursor(true, button, FIRE_BALL));
		CHECK_FALSE(TeleportsToCursor(true, button, TELEKINESIS));
		CHECK_FALSE(TeleportsToCursor(true, button, 0));
		CHECK_FALSE(TeleportsToCursor(true, button, NO_SKILL));
	}
}

TEST_CASE("the left button is not the one Teleport is on") {
	for (unsigned int button : LEFT)
		CHECK_FALSE(TeleportsToCursor(true, button, SKILL_TELEPORT));
}

TEST_CASE("Teleport keeps its target while the setting is off") {
	for (unsigned int button : RIGHT)
		CHECK_FALSE(TeleportsToCursor(false, button, SKILL_TELEPORT));
}
