#include "doctest.h"
#include <vector>
#include "Modules/Settings/SettingsBindings.h"

/*
 * Which of the settings window's bindings are on a key another has too.
 */

using namespace Settings;

typedef std::vector<std::vector<size_t>> Shares;

TEST_CASE("bindings on keys of their own share nothing") {
	CHECK(Bindings::Sharing({}).empty());
	CHECK(Bindings::Sharing({ 0x41, 0x42, 0x43 }) == Shares{ {}, {}, {} });
}

TEST_CASE("a binding names the others on its key, in their order") {
	CHECK(Bindings::Sharing({ 0x41, 0x42, 0x41 }) == Shares{ { 2 }, {}, { 0 } });
	CHECK(Bindings::Sharing({ 0x70, 0x70, 0x42, 0x70 }) == Shares{ { 1, 3 }, { 0, 3 }, {}, { 0, 1 } });
}

TEST_CASE("bindings nobody has set do not share a key") {
	CHECK(Bindings::Sharing({ 0, 0, 0x41, 0 }) == Shares{ {}, {}, {}, {} });
}
