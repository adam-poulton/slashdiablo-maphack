#include "doctest.h"
#include <set>
#include <string>
#include <vector>
#include "Constants.h"
#include "Modules/Forge/ForgeStore.h"
#include "Modules/Maphack/TownsfolkMarks.h"

/*
 * How the townsfolk are marked on the map: who there is, what one person changes of
 * the mark all of them start from, and how that is kept in the Forge's file.
 */

using namespace TownsfolkMarks;

namespace {

size_t IndexOf(const std::string& key) {
	for (size_t i = 0; i < People().size(); i++)
		if (key == People()[i].key)
			return i;
	FAIL("no such person: " << key);
	return 0;
}

std::vector<Change> Nobody() {
	return std::vector<Change>(People().size());
}

}  // namespace

TEST_CASE("Everyone is listed once, by place and then by name, and no row is two people") {
	std::set<std::string> keys;
	std::set<unsigned int> ids;
	const std::vector<Person>& people = People();
	for (size_t i = 0; i < people.size(); i++) {
		CAPTURE(people[i].name);
		CHECK(keys.insert(people[i].key).second);
		REQUIRE_FALSE(people[i].ids.empty());
		for (unsigned int id : people[i].ids) {
			CHECK(ids.insert(id).second);
			CHECK(PersonOf(id) == (int)i);
		}
		if (i > 0 && people[i].place == people[i - 1].place)
			CHECK(std::string(people[i - 1].name) < people[i].name);
		else if (i > 0)
			CHECK(people[i - 1].place < people[i].place);
	}
}

TEST_CASE("Somebody with a row for each act is one person") {
	const int cain = (int)IndexOf("cain");
	for (unsigned int id : { 146u, 244u, 245u, 246u, 265u, 520u })
		CHECK(PersonOf(id) == cain);
	CHECK(PersonOf(512) == PersonOf(527));		// Anya, and Anya frozen
}

TEST_CASE("A monster, and an Ancient's statue, is nobody") {
	CHECK(PersonOf(0) == -1);
	CHECK(PersonOf(537) == -1);
	CHECK(PersonOf(100000) == -1);
}

TEST_CASE("All townsfolk start as the game draws them") {
	const Mark game;
	CHECK(game.style == UnitMarks::CrossStyle(0x20));
	CHECK(game.named);
	CHECK(game.nameColor == Gold);
	CHECK(Change().Over(game).style == game.style);
	CHECK(Change().Over(game).named);
	CHECK(Change().Over(game).nameColor == Gold);
}

TEST_CASE("A person changes only the parts they have of their own") {
	Mark everyone;
	everyone.nameColor = Blue;
	everyone.style.line = true;

	Change color;
	color.nameColor = Green + 1;
	CHECK(color.Over(everyone).nameColor == Green);
	CHECK(color.Over(everyone).named);
	CHECK(color.Over(everyone).style == everyone.style);

	Change hidden;
	hidden.name = NameHidden;
	CHECK_FALSE(hidden.Over(everyone).named);
	CHECK(hidden.Over(everyone).nameColor == Blue);

	Change star;
	star.setsIcon = true;
	star.style.icon = MapIcon::Star;
	CHECK(star.Over(everyone).style.icon == MapIcon::Star);
	CHECK(star.Over(everyone).style.line);
	CHECK(star.Over(everyone).named);
}

TEST_CASE("A person's name can be shown while everyone else's is hidden") {
	Mark everyone;
	everyone.named = false;
	Change shown;
	shown.name = NameShown;
	CHECK(shown.Over(everyone).named);
	CHECK_FALSE(Change().Over(everyone).named);
}

TEST_CASE("White is a colour of its own and not the lack of a change") {
	Change white;
	white.nameColor = White + 1;
	CHECK(white.Over(Mark()).nameColor == White);

	std::vector<Change> changes = Nobody(), read;
	changes[0] = white;
	REQUIRE(FromJson(ToJson(changes), read));
	CHECK(read == changes);
}

TEST_CASE("Only who is changed is written, and of them only what is") {
	std::vector<Change> changes = Nobody();
	CHECK(ToJson(changes) == "{}");
	CHECK(ToJson({}) == "{}");

	Change& akara = changes[IndexOf("akara")];
	akara.name = NameShown;
	akara.nameColor = DarkGreen + 1;
	Change& cain = changes[IndexOf("cain")];
	cain.setsIcon = true;
	cain.style.icon = MapIcon::Star;
	cain.style.fillColor = 0x84;
	cain.style.borderColor = MapIcon::NoColor;
	cain.line = UnitMarks::LineOff;
	CHECK(ToJson(changes) ==
		R"({"cain":{"icon":"star","size":4,"fill":"0x84","border":"none","borderWidth":1,)"
		R"("line":"none"},"akara":{"name":"shown","nameColor":"dark green"}})");

	std::vector<Change> read;
	REQUIRE(FromJson(ToJson(changes), read));
	CHECK(read == changes);
}

TEST_CASE("What cannot be read of the people is passed over") {
	std::vector<Change> read;
	REQUIRE(FromJson(R"({ "nobody": { "name": "hidden" }, "gheed": 3,
		"charsi": { "name": "loud", "nameColor": "RED", "icon": "banana" } })", read));
	REQUIRE(read.size() == People().size());
	CHECK(read[IndexOf("gheed")] == Change());
	Change red;
	red.nameColor = Red + 1;
	CHECK(read[IndexOf("charsi")] == red);

	CHECK_FALSE(FromJson("[]", read));
	CHECK(read == Nobody());
	CHECK_FALSE(FromJson("{", read));
	CHECK(read == Nobody());
}

TEST_CASE("The list of changes moves on only when one changes") {
	ChangeList list(Nobody());
	CHECK(list.Json() == "{}");
	const unsigned int first = list.Revision();

	// A colour chosen for a part that is not changed is not a change.
	std::vector<Change> changes = Nobody();
	changes[0].style.fillColor = 0x84;
	list.Set(changes);
	CHECK(list.Revision() == first);

	changes[0].name = NameHidden;
	list.Set(changes);
	CHECK(list.Revision() != first);
	CHECK(list.Get()[0].name == NameHidden);
	REQUIRE(list.SetJson("{}"));
	CHECK(list.Get() == Nobody());
}

TEST_CASE("A name stands where the game puts it until its marker is taller than the X") {
	MapIconStyle style = Mark().style;
	CHECK(NameRise(style) == 10);
	style.icon = MapIcon::None;
	CHECK(NameRise(style) == 10);
	style.icon = MapIcon::Square;
	style.size = 1;
	CHECK(NameRise(style) == 10);

	for (int icon = 0; icon < MapIcon::IconCount; icon++) {
		style.icon = icon;
		for (unsigned int size = MapIcon::MinSize; size <= MapIcon::MaxSize; size++) {
			style.size = size;
			const int top = MapIcon::Extent(
				MapIcon::Rasterize((MapIcon::Icon)icon, size, 1)).y;
			const int gameTop = MapIcon::Extent(
				MapIcon::Rasterize(MapIcon::Cross, 4, 1)).y;
			CHECK(top + NameRise(style) >= gameTop + 10);
		}
	}
}

TEST_CASE("Whether all townsfolk are named is kept in their marker") {
	ForgeStore store;
	const std::string text = R"({ "version": 1, "townsfolk": { "all": { "name": false } } })";
	REQUIRE(store.Load(text));
	bool named = true;
	store.BindFlag("townsfolk", "all", "name", &named, true);
	CHECK_FALSE(named);
	CHECK_FALSE(store.HasChanges());

	named = true;
	CHECK(store.HasChanges());
	std::string saved;
	REQUIRE(store.SaveOnto(text, saved));
	CHECK(saved == "{\n  \"version\": 1\n}\n");
}
