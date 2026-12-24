#include "doctest.h"
#include "Modules/QuickCast/CastHold.h"

/*
 * Quick cast without the game.
 *
 * A skill key picks its slot's skill and the game is given a click of the
 * button that skill is on: a press, the button kept down on every pass of the
 * loop while the key is, and a release. The game is owed a release for every
 * press it had, whatever ends the cast, and never a second press before it.
 */

using CastHold::Ally;
using CastHold::BuffRound;
using CastHold::CanBegin;
using CastHold::Click;
using CastHold::Hold;
using CastHold::KeyFunction;
using CastHold::LeftButton;
using CastHold::Nearest;
using CastHold::OnPanel;
using CastHold::SkillUse;
using CastHold::VirtualKey;

TEST_CASE("the first eight skill slots are key functions 14 to 21") {
	CHECK(KeyFunction(0) == 14);
	CHECK(KeyFunction(7) == 21);
}

TEST_CASE("the expansion's eight skill slots are key functions 46 to 53") {
	CHECK(KeyFunction(8) == 46);
	CHECK(KeyFunction(15) == 53);
}

TEST_CASE("a slot there is none of has no key function") {
	CHECK(KeyFunction(-1) == -1);
	CHECK(KeyFunction(16) == -1);
}

TEST_CASE("a keyboard key is watched as itself") {
	CHECK(VirtualKey(0x70) == 0x70);	// F1
	CHECK(VirtualKey('Q') == 'Q');
	CHECK(VirtualKey(0xFF) == 0xFF);
}

TEST_CASE("the mouse buttons the game numbers from 0x100 are watched as Windows numbers them") {
	CHECK(VirtualKey(0x100) == 0x04);
	CHECK(VirtualKey(0x101) == 0x05);
	CHECK(VirtualKey(0x102) == 0x06);
}

TEST_CASE("the wheel and an unbound key have nothing to watch") {
	CHECK(VirtualKey(0x103) == 0);
	CHECK(VirtualKey(0x104) == 0);
	CHECK(VirtualKey(0xFFFF) == 0);
	CHECK(VirtualKey(0) == 0);
}

TEST_CASE("with no panel open the cursor is on none") {
	CHECK_FALSE(OnPanel(0, 100, 100, 800, 600));
	CHECK_FALSE(OnPanel(0, 700, 100, 800, 600));
}

TEST_CASE("the left panel covers the left half above the control bar") {
	CHECK(OnPanel(2, 100, 100, 800, 600));
	CHECK(OnPanel(2, 399, 552, 800, 600));
	CHECK_FALSE(OnPanel(2, 400, 100, 800, 600));
	CHECK_FALSE(OnPanel(2, 100, 553, 800, 600));
}

TEST_CASE("the right panel covers the right half above the control bar") {
	CHECK(OnPanel(1, 700, 100, 800, 600));
	CHECK(OnPanel(1, 401, 552, 800, 600));
	CHECK_FALSE(OnPanel(1, 400, 100, 800, 600));
	CHECK_FALSE(OnPanel(1, 700, 553, 800, 600));
}

TEST_CASE("with both panels open the cursor is on one wherever it is") {
	CHECK(OnPanel(3, 100, 100, 800, 600));
	CHECK(OnPanel(3, 700, 590, 800, 600));
}

namespace {
	unsigned int Key(int slot) {
		return 1u << slot;
	}

	// One pass of the game's loop, with the keys of these slots down.
	Click Pass(Hold& hold, unsigned int down, bool canKeep = true, bool canPress = true,
			bool canBegin = true) {
		hold.KeysDown(down);
		return hold.Step(canKeep, canPress, canBegin);
	}
}

TEST_CASE("nothing is done while no key has picked a skill") {
	Hold hold;
	CHECK(Pass(hold, 0) == Click::Nothing);
	CHECK(hold.Pressed() == -1);
	CHECK(hold.Waiting() == -1);
}

TEST_CASE("a key that is down but picked no skill is not a hold") {
	Hold hold;
	CHECK(Pass(hold, Key(3)) == Click::Nothing);
	hold.Begin(5);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(Pass(hold, Key(3)) == Click::Release);
	CHECK(Pass(hold, Key(3)) == Click::Nothing);
}

TEST_CASE("a key that picks a skill presses on the next pass") {
	Hold hold;
	hold.Begin(3);
	CHECK(hold.Waiting() == 3);
	CHECK_FALSE(hold.Resuming());
	CHECK(Pass(hold, Key(3)) == Click::Press);
	CHECK(hold.Pressed() == 3);
	CHECK(hold.Waiting() == -1);
}

TEST_CASE("the button is kept down for as long as the key is") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	CHECK(Pass(hold, Key(3)) == Click::Keep);
	CHECK(Pass(hold, Key(3)) == Click::Keep);
	CHECK(hold.Pressed() == 3);
}

TEST_CASE("letting go of the key releases, once") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	Pass(hold, Key(3));
	CHECK(Pass(hold, 0) == Click::Release);
	CHECK(hold.Pressed() == -1);
	CHECK(Pass(hold, 0) == Click::Nothing);
}

TEST_CASE("a tap is a press and a release") {
	Hold hold;
	hold.Begin(0);
	CHECK(Pass(hold, 0) == Click::Press);
	CHECK(Pass(hold, 0) == Click::Release);
	CHECK(Pass(hold, 0) == Click::Nothing);
}

TEST_CASE("a tap on its own is not kept for a click that can begin a use") {
	Hold hold;
	hold.Begin(0);
	CHECK(Pass(hold, 0, true, true, false) == Click::Press);
	CHECK(Pass(hold, 0, true, true, false) == Click::Release);
}

TEST_CASE("a skill that can no longer be cast is released though the key is down") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	CHECK(Pass(hold, Key(3), false) == Click::Release);
	CHECK(Pass(hold, Key(3), false) == Click::Nothing);
}

TEST_CASE("a press that cannot be made is dropped, and the key has to go down again") {
	Hold hold;
	hold.Begin(3);
	CHECK(Pass(hold, Key(3), false, false) == Click::Nothing);
	CHECK(hold.Waiting() == -1);
	CHECK(Pass(hold, Key(3)) == Click::Nothing);
}

TEST_CASE("a second key releases the first before its own press") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	hold.Begin(5);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Release);
	CHECK(hold.Pressed() == -1);
	CHECK(hold.Waiting() == 5);
	CHECK_FALSE(hold.Resuming());
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 5);
}

TEST_CASE("the last key to go down before a pass is the one pressed") {
	Hold hold;
	hold.Begin(3);
	hold.Begin(5);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 5);
}

TEST_CASE("a slot there is none of is not waited on") {
	Hold hold;
	hold.Begin(-1);
	hold.Begin(16);
	CHECK(hold.Waiting() == -1);
}

TEST_CASE("a reset owes the game nothing and goes back to nothing") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	hold.Begin(5);
	hold.Reset();
	CHECK(hold.Pressed() == -1);
	CHECK(hold.Waiting() == -1);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Nothing);
}

/*
 * A key held under a newer one carries on when the newer one comes up.
 */

namespace {
	// Slot 3 held and casting, then slot 5 pressed over it and casting too.
	Hold FiveOverThree() {
		Hold hold;
		hold.Begin(3);
		Pass(hold, Key(3));
		hold.Begin(5);
		Pass(hold, Key(3) | Key(5));
		Pass(hold, Key(3) | Key(5));
		return hold;
	}
}

TEST_CASE("a held key carries on once the key pressed over it comes up") {
	Hold hold = FiveOverThree();
	CHECK(hold.Pressed() == 5);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Keep);
	CHECK(Pass(hold, Key(3)) == Click::Release);
	CHECK(hold.Waiting() == 3);
	CHECK(hold.Resuming());
	CHECK(Pass(hold, Key(3)) == Click::Press);
	CHECK(hold.Pressed() == 3);
	CHECK_FALSE(hold.Resuming());
	CHECK(Pass(hold, Key(3)) == Click::Keep);
	CHECK(Pass(hold, 0) == Click::Release);
	CHECK(Pass(hold, 0) == Click::Nothing);
}

TEST_CASE("a held key let go of under another does not carry on") {
	Hold hold = FiveOverThree();
	CHECK(Pass(hold, Key(5)) == Click::Keep);
	CHECK(Pass(hold, 0) == Click::Release);
	CHECK(Pass(hold, 0) == Click::Nothing);
}

TEST_CASE("a held key let go of before its press is made again is not pressed") {
	Hold hold = FiveOverThree();
	CHECK(Pass(hold, Key(3)) == Click::Release);
	CHECK(Pass(hold, 0) == Click::Nothing);
	CHECK(hold.Waiting() == -1);
	CHECK_FALSE(hold.Resuming());
}

TEST_CASE("held keys carry on newest first") {
	Hold hold = FiveOverThree();
	hold.Begin(7);
	Pass(hold, Key(3) | Key(5) | Key(7));
	Pass(hold, Key(3) | Key(5) | Key(7));
	CHECK(hold.Pressed() == 7);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Release);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 5);
	CHECK(Pass(hold, Key(3)) == Click::Release);
	CHECK(Pass(hold, Key(3)) == Click::Press);
	CHECK(hold.Pressed() == 3);
}

TEST_CASE("a held key pressed again is the newest") {
	Hold hold = FiveOverThree();
	Pass(hold, Key(5));
	hold.Begin(3);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Release);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 3);
	CHECK(Pass(hold, Key(5)) == Click::Release);
	CHECK(Pass(hold, Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 5);
}

TEST_CASE("a tap over a held key is kept until a click of it can begin a use") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	hold.Begin(5);
	CHECK(Pass(hold, Key(3), true, true, false) == Click::Release);
	CHECK(Pass(hold, Key(3), true, true, false) == Click::Press);
	CHECK(Pass(hold, Key(3), true, true, false) == Click::Keep);
	CHECK(Pass(hold, Key(3), true, true, true) == Click::Keep);
	CHECK(hold.Pressed() == 5);
	CHECK(Pass(hold, Key(3), true, true, false) == Click::Release);
	CHECK(Pass(hold, Key(3), true, true, false) == Click::Press);
	CHECK(hold.Pressed() == 3);
}

TEST_CASE("a tap over a held key whose press can begin a use is not kept") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	hold.Begin(5);
	CHECK(Pass(hold, Key(3)) == Click::Release);
	CHECK(Pass(hold, Key(3)) == Click::Press);
	CHECK(Pass(hold, Key(3)) == Click::Release);
	CHECK(hold.Waiting() == 3);
}

TEST_CASE("a tap over a held key has its turn though the held key comes up meanwhile") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	hold.Begin(5);
	Pass(hold, Key(3), true, true, false);
	Pass(hold, Key(3), true, true, false);
	CHECK(Pass(hold, 0, true, true, false) == Click::Keep);
	CHECK(Pass(hold, 0, true, true, true) == Click::Keep);
	CHECK(Pass(hold, 0) == Click::Release);
	CHECK(Pass(hold, 0) == Click::Nothing);
}

TEST_CASE("a held key carries on when the press over it is dropped") {
	Hold hold;
	hold.Begin(3);
	Pass(hold, Key(3));
	hold.Begin(5);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Release);
	CHECK(Pass(hold, Key(3) | Key(5), true, false) == Click::Nothing);
	CHECK(hold.Waiting() == 3);
	CHECK(hold.Resuming());
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 3);
	CHECK(Pass(hold, Key(3)) == Click::Keep);
}

TEST_CASE("one that cannot carry on is passed over for the one under it") {
	Hold hold = FiveOverThree();
	hold.Begin(7);
	Pass(hold, Key(3) | Key(5) | Key(7));
	Pass(hold, Key(3) | Key(5) | Key(7));
	Pass(hold, Key(3) | Key(5));
	CHECK(hold.Waiting() == 5);
	CHECK(Pass(hold, Key(3) | Key(5), true, false) == Click::Nothing);
	CHECK(hold.Waiting() == 3);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Press);
	CHECK(hold.Pressed() == 3);
}

TEST_CASE("a skill that can no longer be cast ends the holds under it") {
	Hold hold = FiveOverThree();
	CHECK(Pass(hold, Key(3) | Key(5), false) == Click::Release);
	CHECK(hold.Waiting() == -1);
	CHECK(Pass(hold, Key(3) | Key(5)) == Click::Nothing);
}

TEST_CASE("a click can begin a use from standing, walking and running, in town and out") {
	for (unsigned int mode = 0; mode < 20; mode++) {
		CAPTURE(mode);
		CHECK(CanBegin(mode) == (mode == 1 || mode == 2 || mode == 3 || mode == 5 || mode == 6));
	}
}

/*
 * The left button walks as well as casts. A hold of it is a cast when it was
 * pressed on a unit, or for as long as the player is kept standing still.
 */

TEST_CASE("a left button that is up is not casting") {
	LeftButton button;
	CHECK_FALSE(button.Step(false, false, false));
	CHECK_FALSE(button.Step(false, true, true));
}

TEST_CASE("a left button pressed on a unit casts until it comes up") {
	LeftButton button;
	CHECK(button.Step(true, true, false));
	// The unit dies and the click in progress is on the ground from then on.
	CHECK(button.Step(true, false, false));
	CHECK_FALSE(button.Step(false, false, false));
}

TEST_CASE("a left button pressed on the ground walks, and goes on walking over a unit") {
	LeftButton button;
	CHECK_FALSE(button.Step(true, false, false));
	CHECK_FALSE(button.Step(true, true, false));
}

TEST_CASE("a walk casts while the player is stood still, and walks again after") {
	LeftButton button;
	CHECK_FALSE(button.Step(true, false, false));
	CHECK(button.Step(true, false, true));
	CHECK_FALSE(button.Step(true, false, false));
}

TEST_CASE("a left button pressed standing still casts") {
	LeftButton button;
	CHECK(button.Step(true, false, true));
}

TEST_CASE("each press of the left button is judged afresh") {
	LeftButton button;
	CHECK(button.Step(true, true, false));
	button.Step(false, false, false);
	CHECK_FALSE(button.Step(true, false, false));
}

/*
 * A skill that needs a corpse is used on the one nearest the cursor.
 */

TEST_CASE("nothing out of range is the nearest") {
	Nearest nearest(100, 100, 15);
	CHECK_FALSE(nearest.Offer(116, 100));
	CHECK_FALSE(nearest.Offer(111, 111));
}

TEST_CASE("a point at the edge of the range is in it") {
	Nearest nearest(100, 100, 15);
	CHECK(nearest.Offer(115, 100));
	Nearest diagonal(100, 100, 15);
	CHECK(diagonal.Offer(109, 112));
}

TEST_CASE("a nearer point replaces the nearest, and a farther one does not") {
	Nearest nearest(100, 100, 15);
	CHECK(nearest.Offer(110, 100));
	CHECK(nearest.Offer(100, 95));
	CHECK_FALSE(nearest.Offer(107, 100));
	CHECK(nearest.Offer(100, 100));
}

TEST_CASE("the first of two points as near as each other is kept") {
	Nearest nearest(100, 100, 15);
	CHECK(nearest.Offer(104, 100));
	CHECK_FALSE(nearest.Offer(100, 104));
	CHECK_FALSE(nearest.Offer(96, 100));
}

TEST_CASE("distances are taken on a map far from its origin") {
	Nearest nearest(30000, 30000, 15);
	CHECK_FALSE(nearest.Offer(0, 0));
	CHECK(nearest.Offer(30003, 29996));
}

/*
 * A use of a skill is seen to begin from the player's animation. 1 is standing
 * and 10 is casting.
 */

TEST_CASE("standing and walking are no use of a skill") {
	SkillUse use;
	CHECK_FALSE(use.Step(1, 0));
	CHECK_FALSE(use.Step(2, 3));
	CHECK_FALSE(use.Step(2, 0));
	CHECK_FALSE(use.Step(4, 0));
}

TEST_CASE("a cast begins once, however long it plays") {
	SkillUse use;
	use.Step(1, 0);
	CHECK(use.Step(10, 0));
	CHECK_FALSE(use.Step(10, 1));
	CHECK_FALSE(use.Step(10, 1));
	CHECK_FALSE(use.Step(10, 8));
	CHECK_FALSE(use.Step(1, 0));
}

TEST_CASE("a held cast begins again each time its animation starts over") {
	SkillUse use;
	CHECK(use.Step(10, 1));
	CHECK_FALSE(use.Step(10, 8));
	CHECK(use.Step(10, 0));
	CHECK_FALSE(use.Step(10, 7));
	CHECK(use.Step(10, 2));
}

TEST_CASE("one kind of use running into another is a new use") {
	SkillUse use;
	CHECK(use.Step(7, 0));
	CHECK(use.Step(10, 4));
}

/*
 * A held buff goes round the allies near the cursor.
 */

namespace {
	const int kRange = 30;

	Ally At(unsigned long long key, int x, bool buffed) {
		Ally ally = { key, x, 0, buffed };
		return ally;
	}
}

TEST_CASE("with no ally in range there is no one to cast on") {
	BuffRound round;
	std::vector<Ally> allies;
	CHECK(round.Next(allies, 0, 0, kRange) == -1);
	allies.push_back(At(1, 31, false));
	CHECK(round.Next(allies, 0, 0, kRange) == -1);
}

TEST_CASE("the nearest ally without the buff comes first, before a nearer one with it") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 2, true), At(2, 20, false), At(3, 10, false) };
	CHECK(round.Next(allies, 0, 0, kRange) == 2);
}

TEST_CASE("an ally goes on being picked until a use begins on it") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 5, false), At(2, 10, false) };
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
	round.Used(1);
	CHECK(round.Next(allies, 0, 0, kRange) == 1);
}

TEST_CASE("an ally cast on waits its turn even before the buff shows on it") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 5, false), At(2, 10, false), At(3, 15, true) };
	round.Used(1);
	CHECK(round.Next(allies, 0, 0, kRange) == 1);
	round.Used(2);
	CHECK(round.Next(allies, 0, 0, kRange) == 2);
}

TEST_CASE("once all have the buff each is renewed in turn, nearest first, and then again") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 12, true), At(2, 4, true), At(3, 8, true) };
	const int order[] = { 1, 2, 0, 1, 2, 0 };
	for (int expected : order) {
		const int next = round.Next(allies, 0, 0, kRange);
		CHECK(next == expected);
		round.Used(allies[next].key);
	}
}

TEST_CASE("an ally that turns up without the buff is seen to before the round goes on") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 4, true), At(2, 8, true) };
	round.Used(1);
	allies.push_back(At(3, 25, false));
	CHECK(round.Next(allies, 0, 0, kRange) == 2);
	round.Used(3);
	CHECK(round.Next(allies, 0, 0, kRange) == 1);
}

TEST_CASE("an ally the buff never took on is tried again when the round comes back to it") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 4, false), At(2, 8, true) };
	round.Used(1);
	CHECK(round.Next(allies, 0, 0, kRange) == 1);
	round.Used(2);
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
}

TEST_CASE("allies out of range neither get the buff nor hold the round up") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 4, true), At(2, 40, false) };
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
	round.Used(1);
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
	round.Used(2);
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
}

TEST_CASE("a new hold starts the round over") {
	BuffRound round;
	std::vector<Ally> allies = { At(1, 4, true), At(2, 8, true) };
	round.Used(1);
	CHECK(round.Next(allies, 0, 0, kRange) == 1);
	round.Reset();
	CHECK(round.Next(allies, 0, 0, kRange) == 0);
}

TEST_CASE("the same number is two allies when one is a player and one a monster") {
	BuffRound round;
	const unsigned long long player = 7;
	const unsigned long long monster = (1ull << 32) | 7;
	std::vector<Ally> allies = { At(player, 4, true), At(monster, 8, true) };
	round.Used(player);
	CHECK(round.Next(allies, 0, 0, kRange) == 1);
}
