#pragma once
#include <map>
#include <string>
#include <vector>

// How long the buffs on the player have left.
//
// The server says when a state begins on a unit and when it ends, and with the
// state which skill gave it and at what level. It never says how long the state
// will last. That is what the skill's formula comes to for whoever used it, which
// the client can work out as it does for a skill's description.
//
// For nearly every skill that is the same whoever used it. The exceptions among
// the states one unit gives another are the barbarian's three war cries, each of
// which lasts longer for the points its caster has in the other two, and nobody
// is told what another player's points are. A war cry from somebody else is
// timed by what a barbarian of that level is taken to have, which is a guess,
// until one like it has been watched from its beginning to its end. From then it
// is timed by how long that one lasted.
namespace BuffTimer {
	// The game runs 25 frames a second, and a skill says how long it lasts in them.
	constexpr unsigned long long FrameMs = 40;

	// How long after the player was last seen using a skill a state it gives is
	// taken to have come from that use. The server applies the state part of the
	// way through the cast and its word arrives a round trip later, by when a
	// player with a slow connection has finished the cast.
	constexpr unsigned long long CastWindowMs = 2000;

	// How long after a state ended the player has to be seen alive for the state
	// to have run out, and how near to a new state's beginning one that ended was
	// replaced by it. Dying ends every state at once, and word of the states can
	// arrive ahead of word of the death.
	constexpr unsigned long long SettleMs = 1000;

	// The skill the player was last seen using, at the level it was used at.
	struct Cast {
		int skill;
		int level;
		unsigned long long seenAt;
		bool seen;

		Cast() : skill(0), level(0), seenAt(0), seen(false) {}
	};

	// Whether a state that began at `at` can have come from the cast.
	bool CameFrom(const Cast& cast, unsigned long long at);

	// What gave a state, as the server sends it with the state.
	struct Origin {
		int skill;
		int level;

		Origin() : skill(0), level(0) {}
		Origin(int skill, int level) : skill(skill), level(level) {}
		bool operator<(const Origin& other) const {
			return skill != other.skill ? skill < other.skill : level < other.level;
		}
	};

	// The barbarian's war cries that reach the party.
	enum WarCry { Shout, BattleOrders, BattleCommand };

	// The points a barbarian has put in each of them, without what items add.
	struct WarCryPoints {
		int shout;
		int battleOrders;
		int battleCommand;

		WarCryPoints() : shout(0), battleOrders(0), battleCommand(0) {}
		WarCryPoints(int shout, int battleOrders, int battleCommand)
			: shout(shout), battleOrders(battleOrders), battleCommand(battleCommand) {}
		int In(WarCry cry) const;
		// The points a cry lasts longer for: those in the other two.
		int InOthers(WarCry cry) const;
	};

	// What a barbarian of a character level is taken to have, in a game of a
	// difficulty that `difficultiesDone` others come before: every point the
	// levels gave, and every one the quests of those earlier difficulties give,
	// after the one in Howl that Shout needs, put in Battle Orders, then Shout,
	// then Battle Command, as far as each is open by that level. The quests of
	// the game's own difficulty are not counted.
	WarCryPoints AssumedWarCries(int level, int difficultiesDone);

	// How many points in the other two cries whoever gave the player a cry at
	// `cryLevel` has, given the points of everybody who may have. One with no
	// points in the cry, or more than its level, cannot have. Of the rest it is
	// the one with the most points in it, the level being those points and what
	// items add, and of two with as many, the one it lasts less long for. None,
	// when nobody can have, is a cry from an item, as Call to Arms gives.
	int GiverSynergy(WarCry cry, int cryLevel, const std::vector<WarCryPoints>& givers);

	// When each timed state runs out. Times are in milliseconds of one clock,
	// whichever the caller keeps.
	class Timers {
		public:
			// The state began at `at` and lasts `frames`, which is what its skill's
			// formula comes to. A state lasting no time that is known, given as none
			// or less, is not timed.
			void Begin(unsigned int state, unsigned long long at, int frames);

			// It began with `frames` only a guess at how long it lasts. It lasts as
			// long as the last state of that origin that was watched to its end
			// did, or else `frames`.
			void BeginGuessed(unsigned int state, unsigned long long at, const Origin& origin,
				int frames);

			// It began with nothing to say how long it lasts.
			void BeginUntimed(unsigned int state);

			// A state that was not on the player began. One that ends as another
			// begins was replaced by it, as Fade is by Burst of Speed, and did not
			// run out.
			void NewState(unsigned long long at);

			// The server ended the state. One whose length was a guess is taken to
			// have run out unless another replaced it.
			void End(unsigned int state, unsigned long long now);

			// Called every frame, with whether the player is alive. Keeps how long a
			// state that ran out lasted, once the player has outlived it.
			void Settle(unsigned long long now, bool alive);

			// Forgets every state, as leaving a game does. What has been learned of
			// how long states last is kept.
			void ForgetStates();

			// How long the state has left. False for a state that is not timed, and
			// for one whose time is up though the server has yet to end it.
			bool Remaining(unsigned int state, unsigned long long now, unsigned long long* ms) const;

		private:
			struct Timed {
				unsigned long long at;
				unsigned long long endsAt;
				bool guessed;
				Origin origin;
			};
			struct Ended {
				Origin origin;
				unsigned long long lasted;
				unsigned long long at;
			};

			std::map<unsigned int, Timed> timed;
			std::vector<Ended> ended;
			std::map<Origin, unsigned long long> learned;
			unsigned long long newStateAt = 0;
			bool newStateSeen = false;
	};

	// What is written on an icon for a time left: the seconds of the last minute,
	// minutes and seconds under ten minutes, and whole minutes from there, which
	// is as much as an icon is wide enough for. A second is counted until it is
	// wholly gone, so the last thing written is 1.
	std::string Label(unsigned long long remainingMs);
}
