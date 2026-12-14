#pragma once
#include <set>
#include <vector>

// Which levels the automap reveal still has to work on.
//
// The game holds one automap layer in memory, the one the player is on, and
// brings in another by writing the first to the character's map file and reading
// the second back from it (D2Client 0x62710). A town and the wilderness around it
// share a layer, and nearly every dungeon level has one of its own. So a layer is
// revealed while it is the one in memory: all of its levels together, and no
// other layer until the player is on it.
//
// Pure, so it can be tested without the game. The caller reads a level's layer
// off the game's tables.
namespace RevealPlan {
	const int Acts = 5;

	// One past the highest level number.
	const int LevelLimit = 256;

	// The act's town, which is its first level, and one past its last level.
	// Both are 0 for an act there is not.
	int FirstLevel(int act);
	int EndLevel(int act);

	// The act a level is in, 1 to 5, or 0 for a number no level has.
	int ActOf(int level);

	typedef unsigned int (*LayerOf)(int level);

	class Ledger {
		public:
			Ledger() { Reset(); }

			// Nothing is revealed: a new game.
			void Reset();

			bool LevelRevealed(int level) const;
			bool LayerRevealed(unsigned int layer) const;

			void MarkLevelRevealed(int level);
			void MarkLayerRevealed(unsigned int layer);

			// The levels of the act on the layer that are not yet revealed, in
			// level order.
			std::vector<int> Plan(int act, unsigned int layer, LayerOf layerOf) const;

		private:
			bool revealed[LevelLimit];
			std::set<unsigned int> layers;
	};
}
