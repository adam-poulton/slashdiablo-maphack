#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../Drawing/Atoms/UnitSprite/SpriteSheet.h"

/*
 * The monsters a player fights and the areas they are fought in, as the game's
 * tables give them.
 *
 * Nothing here draws anything or reads the game: Build takes the text of the
 * tables and answers with every monster and every area, each knowing the other
 * by its place in the book, so a panel showing one can lead to the other.
 *
 * A monster is one of three kinds. A base monster is what an area's own lists
 * spawn. A super unique is one base monster that is always found in the same
 * place under a name of its own, with modifiers that never change. A boss is a
 * monster there is only one of, which no area spawns of itself.
 *
 * What a monster is differs by difficulty, and above Normal its level and so
 * its life are the area's rather than its own, which is why both are given for
 * each area it is found in.
 *
 * Where the super uniques and the bosses stand is not in any table: the maps
 * place them. That is held here by hand, and is the one part of the book a
 * realm's edited tables cannot change.
 */
namespace Bestiary {
	enum Difficulty { Normal, Nightmare, Hell, DifficultyCount };

	// In the order they are listed to a player.
	enum Element { Fire, Cold, Lightning, Poison, Magic, Physical, ElementCount };

	// In the order they are listed to a player.
	enum Kind { Boss, SuperUnique, Base, KindCount };

	// The attacks a monster makes with its own hands, which the tables give a
	// damage each. What its missiles and its skills do is not among them.
	const int AttackCount = 2;

	// A resistance from which nothing of the element gets through.
	const int Immune = 100;

	// The most players a game holds.
	const int MostPlayers = 8;

	struct Range {
		int low, high;

		Range() : low(0), high(0) {};
		Range(int low, int high) : low(low), high(high) {};
		bool operator==(const Range& other) const { return low == other.low && high == other.high; }
		bool operator!=(const Range& other) const { return !(*this == other); }

		// Wide enough to hold the other as well.
		void Include(const Range& other) {
			if (other.low < low) low = other.low;
			if (other.high > high) high = other.high;
		}
	};

	// What a figure for one player in the game is with more of them in it. Each
	// player after the first adds half to a monster's life and to the experience
	// it is worth, and a sixteenth to what its attacks do.
	Range LifeWith(const Range& alone, int players);
	Range DamageWith(const Range& alone, int players);
	Range ExperienceWith(const Range& alone, int players);

	// A monster as it is in one area, with one player in the game.
	struct Sighting {
		int area;			// its place in the book's areas
		int level;
		Range life;
		Range damage[AttackCount];	// before any modifier, zero for an attack it has not got
		// What killing it is worth, before what the game takes off for a
		// character far above or below its level.
		int experience;
	};

	// A monster as it is at one difficulty.
	struct Form {
		int resists[ElementCount];	// percent, with what its modifiers add
		// Every area it is found in, in the order the book lists them. None for
		// a monster nothing places, which the tables alone then answer for.
		std::vector<Sighting> found;
		// Across the areas it is found in.
		Range level;
		Range life;
		Range damage[AttackCount];
		Range experience;

		Form() : resists() {};

		bool ImmuneTo(Element element) const { return resists[element] >= Immune; }
	};

	struct Monster {
		std::string name;
		Kind kind;
		std::string search;				// what a search is matched against, in lower case
		std::vector<unsigned int> rows;	// monstats.txt rows, ascending
		int superUnique;				// superuniques.txt row, or -1 for none
		// For a super unique, the base monster it is one of by its place in the
		// book's monsters. -1 for any other.
		int variantOf;
		// What a super unique always has, as the game words them over its head.
		std::vector<std::string> modifiers;
		bool undead, demon;
		Drawing::Sprite::Look look;
		Form forms[DifficultyCount];

		Monster() : kind(Base), superUnique(-1), variantOf(-1), undead(false), demon(false) {};

		// As it is in an area, or NULL where it is not found there.
		const Sighting* In(Difficulty difficulty, int area) const;
	};

	// An area as it is at one difficulty.
	struct Population {
		int level;					// zero where the tables give none, as for a town
		std::vector<int> monsters;	// by their place in the book: bosses, super uniques, then base monsters
		// How many of its base monsters nothing of each element gets through.
		int immune[ElementCount];

		Population() : level(0), immune() {};
	};

	struct Area {
		std::string name;
		int act;						// from 1
		std::string search;				// what a search is matched against, in lower case
		std::vector<unsigned int> rows;	// levels.txt rows, ascending
		Population forms[DifficultyCount];

		Area() : act(0) {};
	};

	// Monsters by kind and then by name, areas by act and then as the game
	// numbers them.
	struct Book {
		std::vector<Monster> monsters;
		std::vector<Area> areas;
	};

	// The text of the tables the book is read out of.
	struct Tables {
		std::string monStats, monStats2, superUniques, levels, monLvl;
	};

	// name gives the text a string key stands for, empty where it has none.
	Book Build(const Tables& tables, const std::function<std::string(const std::string&)>& name);

	// Hands over the tables, once they have been read from the game's archives.
	void SetTables(const Tables& tables);

	// The game's own book, built the first time it is asked for after the
	// tables and the game's strings are both in; empty until then. Asked for
	// from the thread that draws.
	const Book& All();

	extern const char* const ElementNames[ElementCount];		// "Fire"
	extern const char* const DifficultyNames[DifficultyCount];	// "Nightmare"
	extern const char* const KindNames[KindCount];				// "Super unique"
}
