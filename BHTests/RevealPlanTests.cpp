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

/*
 * The maps a player picks from, and what is revealed as a game starts.
 */

namespace {
	LevelFact Fact(int level, const char* name) {
		LevelFact fact = { level, TableLayer(level), name };
		return fact;
	}

	std::vector<LevelFact> SomeLevels() {
		return {
			Fact(1, "Rogue Encampment"), Fact(2, "Blood Moor"), Fact(3, "Cold Plains"),
			Fact(8, "Den of Evil"),
			Fact(40, "Lut Gholein"), Fact(41, "Rocky Waste"),
			Fact(47, "Sewers Level 1"),
			Fact(66, "Tal Rasha's Tomb"), Fact(67, "Tal Rasha's Tomb"), Fact(68, "Tal Rasha's Tomb"),
			Fact(75, "Kurast Docks"), Fact(92, "Sewers Level 1"),
			Fact(103, "The Pandemonium Fortress"),
			Fact(107, "River of Flame"), Fact(108, "Chaos Sanctuary"),
			Fact(109, "Harrogath"), Fact(131, "Throne of Destruction"),
		};
	}

	const Map* Named(const std::vector<Map>& maps, const std::string& name) {
		for (const Map& map : maps) {
			if (map.name == name)
				return &map;
		}
		return NULL;
	}

	std::vector<Stop> Stops(std::initializer_list<Stop> stops) {
		return std::vector<Stop>(stops);
	}
}

TEST_CASE("a town's map is named for the town and the wilderness on its layer") {
	const std::vector<Map> maps = Maps(SomeLevels());
	const Map* town = Named(maps, "Act 1: Rogue Encampment and wilderness");
	REQUIRE(town);
	CHECK(town->level == 1);
	CHECK(town->act == 1);
	CHECK(town->layers == std::vector<unsigned int>{ ActOneSurface });
	CHECK_FALSE(Named(maps, "Act 1: Blood Moor"));
}

TEST_CASE("a dungeon's map is named for its level, under its act") {
	const std::vector<Map> maps = Maps(SomeLevels());
	const Map* den = Named(maps, "Act 1: Den of Evil");
	REQUIRE(den);
	CHECK(den->level == DenOfEvil);
	CHECK(den->layers == std::vector<unsigned int>{ TableLayer(DenOfEvil) });
}

TEST_CASE("levels that share a dungeon layer are one map named for them all") {
	const std::vector<Map> maps = Maps(SomeLevels());
	const Map* chaos = Named(maps, "Act 4: River of Flame and Chaos Sanctuary");
	REQUIRE(chaos);
	CHECK(chaos->level == 107);
	CHECK(chaos->layers == std::vector<unsigned int>{ ChaosLayer });
}

TEST_CASE("levels of one name in an act are one map of all their layers") {
	const std::vector<Map> maps = Maps(SomeLevels());
	const Map* tombs = Named(maps, "Act 2: Tal Rasha's Tomb");
	REQUIRE(tombs);
	CHECK(tombs->level == 66);
	CHECK(tombs->layers == std::vector<unsigned int>{ TableLayer(66), TableLayer(67), TableLayer(68) });
}

TEST_CASE("levels of one name in two acts are a map in each") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Named(maps, "Act 2: Sewers Level 1"));
	CHECK(Named(maps, "Act 3: Sewers Level 1"));
}

TEST_CASE("the maps are in the order of their first levels, whatever order the levels come in") {
	std::vector<LevelFact> levels = SomeLevels();
	std::reverse(levels.begin(), levels.end());
	const std::vector<Map> maps = Maps(levels);
	REQUIRE(maps.size() == 11);
	for (size_t at = 1; at < maps.size(); at++)
		CHECK(maps[at - 1].level < maps[at].level);
	CHECK(maps.front().name == "Act 1: Rogue Encampment and wilderness");
	CHECK(maps.back().name == "Act 5: Throne of Destruction");
}

TEST_CASE("a level with no name or in no act is in no map") {
	const std::vector<Map> maps = Maps({ Fact(1, "Rogue Encampment"), Fact(9, ""), Fact(0, "None"),
		Fact(137, "Past the end") });
	CHECK(maps.size() == 1);
}

TEST_CASE("nothing chosen and no towns reveals nothing ahead") {
	CHECK(Ahead({}, Maps(SomeLevels()), false, 5, 1, TableLayer).empty());
}

TEST_CASE("a chosen map is revealed ahead by every layer it has") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Ahead({ 107 }, maps, false, 5, 1, TableLayer) == Stops({ { 4, ChaosLayer } }));
	CHECK(Ahead({ 66 }, maps, false, 5, 1, TableLayer)
		== Stops({ { 2, TableLayer(66) }, { 2, TableLayer(67) }, { 2, TableLayer(68) } }));
}

TEST_CASE("what is revealed ahead is by act, whatever order it was chosen in") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Ahead({ 131, 8, 107 }, maps, false, 5, 40, TableLayer)
		== Stops({ { 1, TableLayer(8) }, { 4, ChaosLayer }, { 5, TableLayer(131) } }));
}

TEST_CASE("the towns are every act's town layer, each once with a town that is chosen") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Ahead({ 40 }, maps, true, 5, 8, TableLayer)
		== Stops({ { 1, ActOneSurface }, { 2, ActTwoSurface }, { 3, TableLayer(75) },
			{ 4, TableLayer(103) }, { 5, TableLayer(109) } }));
}

TEST_CASE("the layer the player is on is revealed last") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Ahead({ 8 }, maps, true, 5, 2, TableLayer)
		== Stops({ { 1, TableLayer(8) }, { 2, ActTwoSurface }, { 3, TableLayer(75) },
			{ 4, TableLayer(103) }, { 5, TableLayer(109) }, { 1, ActOneSurface } }));
}

TEST_CASE("a game without the fifth act reveals nothing of it ahead") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Ahead({ 131, 107 }, maps, false, 4, 1, TableLayer) == Stops({ { 4, ChaosLayer } }));
	CHECK(Ahead({}, maps, true, 4, 1, TableLayer).size() == 4);
}

TEST_CASE("a level chosen that is no map's first is passed over") {
	const std::vector<Map> maps = Maps(SomeLevels());
	CHECK(Ahead({ 108, 999 }, maps, false, 5, 1, TableLayer).empty());
}