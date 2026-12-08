#pragma once
#include <map>
#include <string>
#include <vector>
#include "Bestiary.h"

/*
 * What the missiles and the skills of the game's tables do to what they hit,
 * for a monster that fires one.
 *
 * A missile takes its damage from its own row of missiles.txt, or from the row
 * of skills.txt its own row names, or where that row says so from the skill
 * that fired it, at the level it is fired at. Each gives a figure for level
 * one and what each further level adds, by five spans of levels, and the power
 * of two the sum is raised by; the game counts life in 256ths, so a figure here
 * is that sum brought back down to whole life.
 *
 * Nothing here knows of a monster: the bestiary asks with the level a monster
 * fires at, which is its skill's own and what the difficulty adds.
 */
namespace Bestiary {
	// What one missile does when it hits.
	struct Blow {
		int share;			// of its owner's own attack that it carries, in 128ths
		Range physical;
		int element;		// an Element, or NoElement
		Range elemental;	// for poison the whole of it, over the seconds given
		int seconds;

		Blow() : share(0), element(NoElement), seconds(0) {};

		bool Harms() const { return share > 0 || physical.high > 0 || elemental.high > 0; }
	};

	class Spells {
		private:
			// The damage columns a missile and a skill both have.
			struct Figures {
				int share, shift;
				int low, lowSteps[5], high, highSteps[5];
				int element;
				int elementLow, elementLowSteps[5], elementHigh, elementHighSteps[5];
				int length, lengthSteps[3];
			};

			struct Missile {
				Figures figures;
				std::string skill;				// whose figures it takes in place of its own
				bool ofFirer;					// whether it takes those of the skill that fires it
				std::vector<std::string> next;	// the missiles it leaves or bursts into
			};

			struct Skill {
				Figures figures;
				int act;				// the number of what the game does when it is used
				std::string missiles[2];	// what it fires, in the order they are tried
			};

			std::map<std::string, Missile> missiles;
			std::vector<std::string> missileNames;		// in the order of the table
			std::map<std::string, size_t> missilePlaces;
			std::map<std::string, Skill> skills;
			std::vector<int> bonuses;	// levels a difficulty adds to a monster's skill

			static Blow At(const Figures& figures, int level);
			bool Fired(const std::string& name, int level, const Skill* firer, bool follow,
				Blow& blow) const;

		public:
			Spells(const std::string& skills, const std::string& missiles,
				const std::string& difficultyLevels);

			// The levels a difficulty adds to every skill a monster has.
			int Bonus(int difficulty) const;

			// What a missile does at a level, where it does anything.
			bool OfMissile(const std::string& name, int level, Blow& blow) const;

			// What the missile a skill fires does at the skill's level, where it
			// fires one that does anything. A skill that fires another missile
			// for each monster of a family is asked with the monster's place in
			// its family, from zero.
			bool OfSkill(const std::string& name, int level, int place, Blow& blow) const;
	};
}
