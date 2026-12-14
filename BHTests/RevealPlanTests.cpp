#include "doctest.h"
#include "Modules/Maphack/RevealPlan.h"

/*
 * Which levels the automap reveal works on.
 *
 * The layers are Levels.txt's: act I's town, its six wilderness levels, the
 * Burial Grounds and the monastery's outdoor levels share layer 0, act II's town
 * and desert share layer 27, the River of Flame and the Chaos Sanctuary share
 * layer 78, and every other level here has a layer of its own.
 */

using namespace RevealPlan;

namespace {
	const unsigned int ActOneSurface = 0;
	const unsigned int ActTwoSurface = 27;
	const unsigned int ChaosLayer = 78;
	const int DenOfEvil = 8;

	unsigned int TableLayer(int level) {
		switch (level) {
			case 1: case 2: case 3: case 4: case 5: case 6: case 7:
			case 17: case 26: case 27: case 28: case 32: case 33:
				return ActOneSurface;
			case 40: case 41: case 42: case 43: case 44: case 45:
				return ActTwoSurface;
			case 107: case 108:
				return ChaosLayer;
		}
		// Unique for every other level, and clear of the shared ones.
		return 1000 + level;
	}

	void Carry(Ledger& ledger, const std::vector<int>& levels, unsigned int layer) {
		for (int level : levels)
			ledger.MarkLevelRevealed(level);
		ledger.MarkLayerRevealed(layer);
	}
}

TEST_CASE("an act runs from its town to the level before the next act's town") {
	CHECK(FirstLevel(1) == 1);
	CHECK(EndLevel(1) == 40);
	CHECK(FirstLevel(3) == 75);
	CHECK(EndLevel(3) == 103);
	CHECK(FirstLevel(5) == 109);
	CHECK(EndLevel(5) == 137);
}

TEST_CASE("there is no act before the first or after the fifth") {
	CHECK(FirstLevel(0) == 0);
	CHECK(EndLevel(0) == 0);
	CHECK(FirstLevel(6) == 0);
	CHECK(EndLevel(6) == 0);
}

TEST_CASE("a level is in the act whose levels it is among") {
	CHECK(ActOf(1) == 1);
	CHECK(ActOf(39) == 1);
	CHECK(ActOf(40) == 2);
	CHECK(ActOf(108) == 4);
	CHECK(ActOf(109) == 5);
	CHECK(ActOf(136) == 5);
}

TEST_CASE("a number no level has is in no act") {
	CHECK(ActOf(0) == 0);
	CHECK(ActOf(-1) == 0);
	CHECK(ActOf(137) == 0);
}

TEST_CASE("revealing a town's layer reveals the levels that share it and no dungeon") {
	Ledger ledger;
	CHECK(ledger.Plan(1, ActOneSurface, TableLayer)
		== std::vector<int>{ 1, 2, 3, 4, 5, 6, 7, 17, 26, 27, 28, 32, 33 });
}

TEST_CASE("a layer revealed leaves nothing of it to do") {
	Ledger ledger;
	CHECK_FALSE(ledger.LayerRevealed(ActOneSurface));
	Carry(ledger, ledger.Plan(1, ActOneSurface, TableLayer), ActOneSurface);
	CHECK(ledger.LayerRevealed(ActOneSurface));
	CHECK(ledger.Plan(1, ActOneSurface, TableLayer).empty());
}

TEST_CASE("a dungeon entered later is the only level worked on") {
	Ledger ledger;
	Carry(ledger, ledger.Plan(1, ActOneSurface, TableLayer), ActOneSurface);
	CHECK_FALSE(ledger.LayerRevealed(TableLayer(DenOfEvil)));
	CHECK(ledger.Plan(1, TableLayer(DenOfEvil), TableLayer) == std::vector<int>{ DenOfEvil });
}

TEST_CASE("dungeon levels that share a layer are revealed together") {
	Ledger ledger;
	CHECK(ledger.Plan(4, ChaosLayer, TableLayer) == std::vector<int>{ 107, 108 });
}

TEST_CASE("a level revealed on its own is left out when its layer is revealed") {
	Ledger ledger;
	ledger.MarkLevelRevealed(2);
	CHECK(ledger.LevelRevealed(2));
	CHECK_FALSE(ledger.LayerRevealed(ActOneSurface));
	CHECK(ledger.Plan(1, ActOneSurface, TableLayer)
		== std::vector<int>{ 1, 3, 4, 5, 6, 7, 17, 26, 27, 28, 32, 33 });
}

TEST_CASE("one act's layers say nothing of another's") {
	Ledger ledger;
	Carry(ledger, ledger.Plan(1, ActOneSurface, TableLayer), ActOneSurface);
	CHECK(ledger.Plan(2, ActTwoSurface, TableLayer) == std::vector<int>{ 40, 41, 42, 43, 44, 45 });
}

TEST_CASE("a layer the act has no level on reveals nothing") {
	Ledger ledger;
	CHECK(ledger.Plan(2, ActOneSurface, TableLayer).empty());
}

TEST_CASE("an act there is not has nothing to reveal") {
	Ledger ledger;
	CHECK(ledger.Plan(0, ActOneSurface, TableLayer).empty());
	CHECK(ledger.Plan(6, ActOneSurface, TableLayer).empty());
}

TEST_CASE("a new game forgets what was revealed") {
	Ledger ledger;
	Carry(ledger, ledger.Plan(1, ActOneSurface, TableLayer), ActOneSurface);
	ledger.Reset();
	CHECK_FALSE(ledger.LayerRevealed(ActOneSurface));
	CHECK_FALSE(ledger.LevelRevealed(1));
	CHECK(ledger.Plan(1, ActOneSurface, TableLayer).size() == 13);
}

TEST_CASE("a level number out of range is neither revealed nor marked") {
	Ledger ledger;
	ledger.MarkLevelRevealed(-1);
	ledger.MarkLevelRevealed(LevelLimit);
	CHECK_FALSE(ledger.LevelRevealed(-1));
	CHECK_FALSE(ledger.LevelRevealed(LevelLimit));
}
