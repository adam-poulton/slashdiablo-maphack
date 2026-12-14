#pragma once
#include <set>
#include <string>
#include <vector>

// Which levels the automap reveal still has to work on.
//
// The game holds one automap layer in memory, the one the player is on, and
// brings in another by writing the first to the character's map file and reading
// the second back from it (D2Client 0x62710). A town and the wilderness around it
// share a layer, and nearly every dungeon level has one of its own. So a layer is
// revealed while it is the one in memory: all of its levels together, and no
// other layer until the player is on it, but for the ones the player has asked
// for as the game starts.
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

	// A level as the game's tables give it.
	struct LevelFact {
		int level;
		unsigned int layer;
		std::string name;
	};

	// What a player picks to have revealed as the game starts: a layer under
	// the names of its levels, or the several layers of levels that share a name
	// in one act, as Tal Rasha's seven tombs do.
	struct Map {
		int level;			// its first level, which is how a setting names it
		int act;
		std::string name;	// "Act 4: River of Flame and Chaos Sanctuary"
		std::vector<unsigned int> layers;
	};

	// The maps of the game, in level order. A town's is named for the town and
	// the wilderness that shares its layer. A level with no name, or in no act,
	// is left out.
	std::vector<Map> Maps(const std::vector<LevelFact>& levels);

	struct Stop {
		int act;
		unsigned int layer;
	};

	inline bool operator==(const Stop& a, const Stop& b) {
		return a.act == b.act && a.layer == b.layer;
	}

	// The layers revealed as a game starts, ahead of the player being on them:
	// those of the maps chosen, by their first levels, and with `towns` the town
	// layer of every act. Each once, an act's together, and none from an act past
	// `acts`. The layer of the player's level is last where it is among them, so
	// that the automap is left on it.
	std::vector<Stop> Ahead(const std::vector<unsigned int>& chosen, const std::vector<Map>& maps,
		bool towns, int acts, int playerLevel, LayerOf layerOf);
}
