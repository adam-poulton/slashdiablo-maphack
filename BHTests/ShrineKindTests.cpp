#include "doctest.h"
#include "Modules/Maphack/ShrineKind.h"

/*
 * Which kind of shrine an object is.
 *
 * A shrine is OperateFn 2 in objects.txt, and its interact byte is the row of
 * shrines.txt the server rolled for it.
 */

using namespace ShrineKind;

TEST_CASE("a shrine is the kind its row of shrines.txt says") {
	CHECK(Classify(OperateShrine, 1) == Refilling);
	CHECK(Classify(OperateShrine, 2) == Health);
	CHECK(Classify(OperateShrine, 3) == Mana);
	CHECK(Classify(OperateShrine, 6) == Armor);
	CHECK(Classify(OperateShrine, 7) == Combat);
	CHECK(Classify(OperateShrine, 8) == ResistFire);
	CHECK(Classify(OperateShrine, 9) == ResistCold);
	CHECK(Classify(OperateShrine, 10) == ResistLightning);
	CHECK(Classify(OperateShrine, 11) == ResistPoison);
	CHECK(Classify(OperateShrine, 12) == Skill);
	CHECK(Classify(OperateShrine, 13) == ManaRecharge);
	CHECK(Classify(OperateShrine, 14) == Stamina);
	CHECK(Classify(OperateShrine, 15) == Experience);
	CHECK(Classify(OperateShrine, 17) == Portal);
	CHECK(Classify(OperateShrine, 18) == Gem);
	CHECK(Classify(OperateShrine, 19) == Fire);
	CHECK(Classify(OperateShrine, 20) == Monster);
	CHECK(Classify(OperateShrine, 21) == Exploding);
	CHECK(Classify(OperateShrine, 22) == Poison);
}

TEST_CASE("every kind of shrine has one row") {
	unsigned int rows[KindCount] = {};
	for (unsigned int row = 0; row < 256; row++) {
		Kind kind = Classify(OperateShrine, row);
		if (kind != NotMarked)
			rows[kind]++;
	}
	for (int kind = 0; kind < KindCount; kind++)
		CHECK(rows[kind] == 1);
}

TEST_CASE("the rows the game never leaves a shrine as have no kind") {
	CHECK(Classify(OperateShrine, 0) == NotMarked);
	CHECK(Classify(OperateShrine, 4) == NotMarked);
	CHECK(Classify(OperateShrine, 5) == NotMarked);
	CHECK(Classify(OperateShrine, 16) == NotMarked);
}

TEST_CASE("a row past the end of shrines.txt has no kind") {
	CHECK(Classify(OperateShrine, 23) == NotMarked);
	CHECK(Classify(OperateShrine, 0xFF) == NotMarked);
}

TEST_CASE("what is not a shrine has no kind, whatever its interact byte") {
	// A chest: OperateFn 4, whose byte is its trap and lock.
	CHECK(Classify(4, 15) == NotMarked);
	// A well: OperateFn 22.
	CHECK(Classify(22, 2) == NotMarked);
	// The desert obelisk: InitFn 1 as a shrine has, but OperateFn 17.
	CHECK(Classify(17, 12) == NotMarked);
}
