#pragma once
#include <string>
#include <vector>
#include "TownsfolkMarks.h"

struct UnitAny;

// Draws the townsfolk on the automap in the place of the game, which would draw
// each as an X with a name over it. The game still says who is marked and where:
// BH draws from inside the game's own drawing of a unit, so a marker moves with
// whoever it is on and is kept to the map as the game keeps it.
//
// The Forge's Townsfolk tab edits what they are drawn as, and its file holds it.
class Townsfolk {
	private:
		TownsfolkMarks::Mark everyone;
		TownsfolkMarks::ChangeList people;

		// The automap's own copy of both as last saved in the Forge, taken again
		// when the Forge's store moves on (see ForgeStore::Revision), not as the
		// Forge edits them.
		TownsfolkMarks::Mark drawnEveryone;
		std::vector<TownsfolkMarks::Change> drawn;
		unsigned int drawnRevision;

	public:
		Townsfolk();

		// Binds everything to the Forge's file, which reads it.
		void ReadConfig();

		// Registers everything as settings of the module named.
		void Register(const std::string& owner);

		// Takes over drawing the townsfolk, and gives it back.
		void Install();
		void Remove();

		// Draws a unit the game is about to mark, at the point of the automap it
		// would mark it at. False for one that is not of the townsfolk, which is
		// left to the game.
		bool Draw(UnitAny* unit, int x, int y);

		// What all of them start from, and what each has of their own, for the
		// window that edits them.
		TownsfolkMarks::Mark& Everyone() { return everyone; };
		TownsfolkMarks::ChangeList& People() { return people; };

		// Whether the game's own Show Names option is on, without which it draws no
		// names on the automap and neither does BH.
		static bool NamesShown();
};
