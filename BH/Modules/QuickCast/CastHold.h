#pragma once
#include <vector>

// The part of quick cast that needs no game: which key binding a skill slot is,
// which key of the keyboard or mouse to watch for one, where the cursor is no
// use for a cast, what to tell the game on each pass of its loop, which holds
// of the left button are casts, which corpse is the one near the cursor, and
// which ally a buff goes to next.
//
// A cast is a click of the mouse button the skill is on, made for the player:
// pressed when a skill key picks its skill, kept down for as long as the key
// is, and released after it. The game repeats a skill for a button that stays
// down as soon as the last use lets it, which is what makes a held key cast as
// fast as the skill's cast rate and delay allow.
namespace CastHold {

// The game's skill hotkeys, Skill 1 to Skill 16.
const int SLOTS = 16;

// What a slot's hotkey is called in the game's key bindings, which is its place
// in D2Client 1.13c's table of key handlers at 0xF4F10: 14 to 21 are Skill 1 to
// 8, and 46 to 53 are Skill 9 to 16, which the expansion added. -1 for a slot
// there is none of.
int KeyFunction(int slot);

// The virtual key to ask Windows about for the key a binding holds, or 0 where
// there is nothing that can be held down: no key, or the mouse wheel. The game
// numbers the mouse from 0x100 (0x3A3F4): the middle button, the fourth and
// fifth buttons, then the wheel turned up and turned down.
int VirtualKey(unsigned int boundKey);

// Whether the cursor is on a side panel, where the game takes no right click
// for the map (0x44756 and 0x426D0). panels is D2CLIENT_PanelsOpen. A panel
// covers its half of the screen down to the control bar.
bool OnPanel(unsigned int panels, int x, int y, int screenWidth, int screenHeight);

enum Click {
	Nothing,
	Press,		// the button goes down
	Keep,		// the button is still down
	Release,	// the button comes up
};

// Which slot's click the game has been given, and which is waiting to be.
class Hold {
	public:
		Hold();

		// A skill key picked its slot's skill. Its press is made on the next
		// pass, after the release of a click still in progress.
		void Begin(int slot);

		// Forgets both without a release, for when the game they were in is gone.
		void Reset();

		// The slot whose press the game has had and whose release it is owed, and
		// the slot waiting for its press. -1 for none.
		int Pressed() const { return pressed; };
		int Waiting() const { return waiting; };

		// What to do on this pass of the game's loop.
		//
		// keyDown is whether a key of the pressed slot is still down, and canKeep
		// whether its skill can still be cast. canPress is whether the waiting
		// slot's can be, where the cursor is. A press that cannot be made is
		// dropped, as a click that lands on a panel is: the key has to go down
		// again. A slot with no key to hold, bound to the wheel, is released on
		// the pass after its press, which makes it one cast.
		Click Step(bool keyDown, bool canKeep, bool canPress);

	private:
		int pressed;
		int waiting;
};

// How far from the cursor a corpse is looked for, in the map's units. A yard is
// one and a half of them, so this is ten yards.
const int CORPSE_RANGE = 15;

// Whether a held left button is using its skill. The left button also walks: a
// press on open ground without Shift is a walk, and a hold that began as one
// stays one, so that walking past a monster does not become attacking it.
class LeftButton {
	public:
		LeftButton();

		// Once a pass of the game's loop. onUnit is whether the click in
		// progress was pressed on a unit, and standStill whether the player is
		// being kept from walking now, as Shift does.
		bool Step(bool down, bool onUnit, bool standStill);

	private:
		bool held;
		bool cast;
};

// The nearest to a place of the points offered, among those within a range of
// it. The first offered wins a tie.
class Nearest {
	public:
		Nearest(int x, int y, int range);

		// Whether this point is the nearest so far.
		bool Offer(int x, int y);

	private:
		int x;
		int y;
		long long best;		// squared, and past the range until a point is in it
};

// How far from the cursor an ally is looked for, in the map's units: twenty
// yards, which is most of what the screen shows around it.
const int ALLY_RANGE = 30;

// Whether the player began a use of a skill since the pass before, read from
// the animation: one of using a skill that was not playing, or has started
// over. A held cast runs one use into the next with no other animation between.
class SkillUse {
	public:
		SkillUse();

		// mode is the player's, and frame how far its animation has played.
		bool Step(unsigned int mode, unsigned int frame);

	private:
		bool was;
		unsigned int lastMode;
		unsigned int lastFrame;
};

// An ally a buff can be cast on: who it is, where, and whether it has the buff.
struct Ally {
	unsigned long long key;
	int x;
	int y;
	bool buffed;
};

// Which ally a held buff goes to next. The nearest to the cursor without the
// buff comes first. Once every ally in range has it, each has it renewed in
// turn, nearest first, round after round.
class BuffRound {
	public:
		// Forgets who has been seen to, for a new hold.
		void Reset();

		// A use of the skill began on this ally. It waits for the others before
		// its next turn, whether or not the buff has shown on it yet: one that
		// cannot be reached must not hold the rest up.
		void Used(unsigned long long key);

		// The place in allies of the one to cast on, or -1 with none in range
		// of the point.
		int Next(const std::vector<Ally>& allies, int x, int y, int range);

	private:
		std::vector<unsigned long long> seen;

		bool Seen(unsigned long long key) const;
};

}
