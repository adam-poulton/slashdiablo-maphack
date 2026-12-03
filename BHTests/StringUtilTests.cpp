#include "doctest.h"
#include "StringUtil.h"

static std::function<bool(const std::string&)> Within(size_t most) {
	return [most](const std::string& said) { return said.size() <= most; };
}

TEST_CASE("Parts that all fit are joined") {
	CHECK(JoinToFit({ "Ring", "Amulet" }, ", ", Within(12)) == "Ring, Amulet");
	CHECK(JoinToFit({ "Ring" }, ", ", Within(4)) == "Ring");
	CHECK(JoinToFit({}, ", ", Within(0)) == "");
}

TEST_CASE("Parts past the room there is are counted") {
	CHECK(JoinToFit({ "Ring", "Amulet" }, ", ", Within(11)) == "Ring +1");
	CHECK(JoinToFit({ "Ring", "Amulet", "Jewel" }, ", ", Within(18)) == "Ring, Amulet +1");
	CHECK(JoinToFit({ "Fire", "Cold", "Poison" }, " + ", Within(14)) == "Fire + Cold +1");
}

TEST_CASE("A part too long for the count after it is cut short, and not the count") {
	CHECK(JoinToFit({ "Fire resistance", "Cold" }, " + ", Within(18)) == "Fire resistance +1");
	CHECK(JoinToFit({ "Fire resistance", "Cold" }, " + ", Within(17)) == "Fire resista.. +1");
	CHECK(JoinToFit({ "Fire resistance" }, " + ", Within(8)) == "Fire r..");
	CHECK(JoinToFit({ "Fire resistance", "Cold" }, " + ", Within(0)) == ".. +1");
}
