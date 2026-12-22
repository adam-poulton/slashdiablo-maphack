#include "doctest.h"
#include "Modules/Bnet/GameName.h"

using namespace GameName;

TEST_CASE("every choice of game name has a name") {
	CHECK(Names().size() == NextGame + 1);
}

TEST_CASE("the switches of an older settings file say what the name box holds") {
	CHECK(FromSwitches(false, false) == Nothing);
	CHECK(FromSwitches(true, false) == LastGame);
	CHECK(FromSwitches(false, true) == NextGame);
	CHECK(FromSwitches(true, true) == NextGame);
}

TEST_CASE("the next game's number is one more than the last one's") {
	CHECK(After("Baal1") == "Baal2");
	CHECK(After("baal-9") == "baal-10");
	CHECK(After("run 2 of 99") == "run 2 of 100");
	CHECK(After("x01") == "x2");
}

TEST_CASE("a name with no number after a word is kept") {
	CHECK(After("trade") == "trade");
	CHECK(After("1v1 duel") == "1v1 duel");
	CHECK(After("123") == "123");
	CHECK(After("") == "");
}

TEST_CASE("a number too long for the name box starts again at 1") {
	CHECK(After("chaosrunners 98") == "chaosrunners 99");
	CHECK(After("chaosrunners 99") == "chaosrunners 1");
	CHECK(After("chaosrunner 99") == "chaosrunner 100");
	CHECK(After("a99999999999999") == "a1");
}
