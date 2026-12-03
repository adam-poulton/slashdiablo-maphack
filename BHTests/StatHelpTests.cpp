#include "doctest.h"
#include <string>
#include "StatHelp.h"
#include "TableFixture.h"

/*
 * What a stat is said to be, over the game's own ItemStatCost.txt.
 */

TEST_CASE("A stat is described by the game's own text for it") {
	TableFixture::Load();
	CHECK(StatHelp::For("strength") == "to Strength");
	CHECK(StatHelp::For("item_healafterkill") == "Life after each Kill");
}

TEST_CASE("What the game fills in is shown as something to read") {
	TableFixture::Load();
	CHECK(StatHelp::For("item_skillonattack") ==
		"#% Chance to cast level # [skill] on attack");
	CHECK(StatHelp::For("item_aura") == "Level # [skill] Aura When Equipped");
}

TEST_CASE("A stat the game has no text for is described briefly, or not at all") {
	TableFixture::Load();
	CHECK(StatHelp::For("item_numsockets") == "Number of sockets");
	CHECK(StatHelp::For("unused183") == "");
	CHECK(StatHelp::For("nosuchstat") == "");
}
