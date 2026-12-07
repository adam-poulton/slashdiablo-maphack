#include "doctest.h"
#include <map>
#include <set>
#include <string>
#include <vector>
#include "Catalogue/Bestiary.h"

/*
 * What the bestiary makes of the game's monster and area tables, stood up from
 * tables written here with no game running.
 *
 * The tables are hand written rather than the game's: each holds the few rows
 * a rule is about, under the columns the bestiary reads. The areas keep the
 * numbers the game gives them, since that is what a super unique or a boss is
 * placed by.
 */

using namespace Bestiary;

namespace {

typedef std::map<std::string, std::string> Cells;

Cells With(Cells cells, const Cells& more) {
	for (const std::pair<const std::string, std::string>& cell : more)
		cells[cell.first] = cell.second;
	return cells;
}

// The rows as a table under every column any of them fills.
std::string Text(const std::vector<Cells>& rows) {
	std::set<std::string> columns;
	for (const Cells& row : rows)
		for (const std::pair<const std::string, std::string>& cell : row)
			columns.insert(cell.first);
	std::string text;
	for (const std::string& column : columns)
		text += column + "\t";
	text += "\r\n";
	for (const Cells& row : rows) {
		for (const std::string& column : columns) {
			Cells::const_iterator cell = row.find(column);
			text += (cell == row.end() ? std::string() : cell->second) + "\t";
		}
		text += "\r\n";
	}
	return text;
}

// A monster a player fights, level 1, 36 and 67, with half to one and a half
// times the life its level gives.
Cells Mon(const std::string& id, int number, const std::string& name) {
	return { { "Id", id }, { "hcIdx", std::to_string(number) }, { "NameStr", name },
		{ "MonStatsEx", id }, { "Code", "FA" }, { "enabled", "1" }, { "killable", "1" },
		{ "Level", "1" }, { "Level(N)", "36" }, { "Level(H)", "67" },
		{ "minHP", "50" }, { "maxHP", "150" }, { "MinHP(N)", "50" }, { "MaxHP(N)", "150" },
		{ "MinHP(H)", "50" }, { "MaxHP(H)", "150" } };
}

Cells Zone(int id, const std::string& name, int act, int normal, int nightmare, int hell) {
	return { { "Id", std::to_string(id) }, { "LevelName", name }, { "Act", std::to_string(act) },
		{ "MonLvl1Ex", std::to_string(normal) }, { "MonLvl2Ex", std::to_string(nightmare) },
		{ "MonLvl3Ex", std::to_string(hell) } };
}

Cells Unique(const std::string& key, int number, const std::string& name,
		const std::string& monster) {
	return { { "Superunique", key }, { "hcIdx", std::to_string(number) }, { "Name", name },
		{ "Class", monster } };
}

// Life of ten times the level in Normal, a hundred in Nightmare and a thousand in
// Hell, damage of twice, three and four times the level, and experience of
// five, six and seven times it.
std::string LifeTable() {
	std::string text = "Level\tL-HP\tL-HP(N)\tL-HP(H)\tL-DM\tL-DM(N)\tL-DM(H)"
		"\tL-XP\tL-XP(N)\tL-XP(H)\r\n";
	for (int level = 0; level <= 110; level++) {
		text += std::to_string(level);
		for (int each : { 10, 100, 1000, 2, 3, 4, 5, 6, 7 })
			text += "\t" + std::to_string(level * each);
		text += "\r\n";
	}
	return text;
}

std::string Words(const std::string& key) {
	if (key == "Dummy")
		return "dummy";
	return key;
}

Book Read(const std::vector<Cells>& monsters, const std::vector<Cells>& zones,
		const std::vector<Cells>& uniques = {}, const std::vector<Cells>& looks = {}) {
	Tables tables;
	tables.monStats = Text(monsters);
	tables.levels = Text(zones);
	tables.superUniques = Text(uniques);
	tables.monStats2 = Text(looks);
	tables.monLvl = LifeTable();
	return Build(tables, Words);
}

const Monster& Named(const Book& book, const std::string& name) {
	for (const Monster& monster : book.monsters)
		if (monster.name == name)
			return monster;
	FAIL("not in the book: " << name);
	return book.monsters[0];
}

int PlaceOf(const Book& book, const std::string& name) {
	for (size_t at = 0; at < book.monsters.size(); at++)
		if (book.monsters[at].name == name)
			return (int)at;
	return -1;
}

std::vector<std::string> NamesIn(const Book& book, const Area& area, Difficulty difficulty) {
	std::vector<std::string> names;
	for (int monster : area.forms[difficulty].monsters)
		names.push_back(book.monsters[monster].name);
	return names;
}

}  // namespace

TEST_CASE("A monster is as strong as itself in Normal and as its area above it") {
	Book book = Read({ Mon("fallen1", 19, "Fallen") }, {
		With(Zone(2, "Blood Moor", 0, 1, 36, 67), { { "mon1", "fallen1" }, { "nmon1", "fallen1" } }),
		With(Zone(3, "Cold Plains", 0, 2, 40, 70), { { "mon1", "fallen1" }, { "nmon1", "fallen1" } }),
	});
	REQUIRE(book.monsters.size() == 1);
	REQUIRE(book.areas.size() == 2);
	const Monster& fallen = book.monsters[0];
	CHECK(fallen.kind == Base);
	CHECK(fallen.rows == std::vector<unsigned int>({ 19 }));

	// Half to one and a half times the ten a level that Normal gives.
	const Sighting* moor = fallen.In(Normal, 0);
	const Sighting* plains = fallen.In(Normal, 1);
	REQUIRE(moor);
	REQUIRE(plains);
	CHECK(moor->level == 1);
	CHECK(plains->level == 1);
	CHECK(moor->life == Range(5, 15));
	CHECK(fallen.forms[Normal].level == Range(1, 1));

	moor = fallen.In(Nightmare, 0);
	plains = fallen.In(Nightmare, 1);
	REQUIRE(moor);
	REQUIRE(plains);
	CHECK(moor->level == 36);
	CHECK(moor->life == Range(1800, 5400));
	CHECK(plains->level == 40);
	CHECK(plains->life == Range(2000, 6000));
	CHECK(fallen.forms[Nightmare].level == Range(36, 40));
	CHECK(fallen.forms[Nightmare].life == Range(1800, 6000));

	CHECK(fallen.forms[Hell].level == Range(67, 70));
	CHECK(fallen.In(Hell, 2) == NULL);
}

TEST_CASE("A monster hits as hard as its level does, by the share its row gives each attack") {
	Cells fallen = With(Mon("fallen1", 19, "Fallen"), { { "A1MinD", "50" }, { "A1MaxD", "100" },
		{ "A1MinD(H)", "50" }, { "A1MaxD(H)", "100" }, { "A2MinD(H)", "200" },
		{ "A2MaxD(H)", "300" } });
	Cells fixed = With(Mon("fixed1", 20, "Fixed"), { { "noRatio", "1" }, { "A1MinD", "7" },
		{ "A1MaxD", "9" } });
	Book book = Read({ fallen, fixed }, { With(Zone(2, "Blood Moor", 0, 1, 36, 80),
		{ { "mon1", "fallen1" }, { "mon2", "fixed1" }, { "nmon1", "fallen1" } }) });

	const Monster& monster = Named(book, "Fallen");
	// Level 1 in Normal, where damage is twice the level.
	CHECK(monster.forms[Normal].damage[0] == Range(1, 2));
	CHECK(monster.forms[Normal].damage[1] == Range(0, 0));
	// The area's level 80 in Hell, where it is four times the level.
	CHECK(monster.forms[Hell].found[0].damage[0] == Range(160, 320));
	CHECK(monster.forms[Hell].damage[1] == Range(640, 960));

	CHECK(Named(book, "Fixed").forms[Normal].damage[0] == Range(7, 9));
}

TEST_CASE("A monster is worth what its level is, by the share its row gives, and a super unique five times that") {
	Cells fallen = With(Mon("fallen1", 19, "Fallen"), { { "Exp", "200" }, { "Exp(H)", "50" } });
	Cells fixed = With(Mon("fixed1", 20, "Fixed"), { { "noRatio", "1" }, { "Exp", "33" } });
	Book book = Read({ fallen, fixed }, {
		With(Zone(3, "Cold Plains", 0, 2, 36, 80),
			{ { "mon1", "fallen1" }, { "mon2", "fixed1" }, { "nmon1", "fallen1" } }),
		With(Zone(4, "Stony Field", 0, 4, 40, 84), { { "nmon1", "fallen1" } }),
	}, { Unique("Bishibosh", 0, "Bishibosh", "fallen1") });

	const Monster& monster = Named(book, "Fallen");
	// Level 1 in Normal, where experience is five times the level.
	CHECK(monster.forms[Normal].experience == Range(10, 10));
	// The areas' levels 80 and 84 in Hell, where it is seven times the level.
	CHECK(monster.forms[Hell].found[0].experience == 280);
	CHECK(monster.forms[Hell].experience == Range(280, 294));

	CHECK(Named(book, "Fixed").forms[Normal].experience == Range(33, 33));
	CHECK(Named(book, "Bishibosh").forms[Normal].experience == Range(50, 50));
}

TEST_CASE("Each player after the first adds half to life and experience and a sixteenth to damage") {
	CHECK(LifeWith(Range(100, 201), 1) == Range(100, 201));
	CHECK(LifeWith(Range(100, 201), 2) == Range(150, 301));
	CHECK(LifeWith(Range(100, 201), 8) == Range(450, 904));
	CHECK(ExperienceWith(Range(11, 11), 8) == Range(49, 49));
	CHECK(DamageWith(Range(16, 32), 2) == Range(17, 34));
	CHECK(DamageWith(Range(16, 32), 8) == Range(23, 46));

	// A count no game holds is the nearest one that it does.
	CHECK(LifeWith(Range(100, 100), 0) == Range(100, 100));
	CHECK(LifeWith(Range(100, 100), 20) == Range(450, 450));
}

TEST_CASE("A boss is as strong as itself everywhere, and stands where the maps put it") {
	Book book = Read({
		With(Mon("andariel", 156, "Andariel"), { { "boss", "1" }, { "Level", "12" },
			{ "Level(N)", "49" }, { "Level(H)", "75" }, { "minHP", "200" }, { "maxHP", "200" },
			{ "MinHP(N)", "200" }, { "MaxHP(N)", "200" }, { "MinHP(H)", "100" }, { "MaxHP(H)", "100" },
			{ "demon", "1" } }),
		With(Mon("diabloclone", 333, "Diablo"), { { "boss", "1" }, { "noRatio", "1" },
			{ "minHP", "500" }, { "maxHP", "600" } }),
		With(Mon("uberdiablo", 705, "Diablo"), { { "boss", "1" } }),
	}, {
		Zone(37, "Catacombs Level 4", 0, 12, 40, 70),
		Zone(136, "Tristram", 4, 50, 75, 83),
	});
	REQUIRE(book.monsters.size() == 3);

	const Monster& andariel = Named(book, "Andariel");
	CHECK(andariel.kind == Boss);
	CHECK(andariel.demon);
	CHECK(andariel.search == "andariel boss demon act boss");
	REQUIRE(andariel.forms[Nightmare].found.size() == 1);
	CHECK(book.areas[andariel.forms[Nightmare].found[0].area].name == "Catacombs Level 4");
	CHECK(andariel.forms[Nightmare].found[0].level == 49);
	CHECK(andariel.forms[Nightmare].life == Range(9800, 9800));
	CHECK(andariel.forms[Hell].life == Range(75000, 75000));

	// One the maps place nowhere is still in the book, and its life is what
	// the table gives where that is not a share of its level's.
	const Monster& clone = Named(book, "Diablo Clone");
	CHECK(clone.kind == Boss);
	CHECK(clone.forms[Hell].found.empty());
	CHECK(clone.forms[Normal].life == Range(500, 600));
	CHECK(clone.search.find("uber diablo") != std::string::npos);

	// An uber and where it stands go by what players call them.
	const Monster& uber = Named(book, "Pandemonium Diablo");
	REQUIRE(uber.forms[Hell].found.size() == 1);
	const Area& tristram = book.areas[uber.forms[Hell].found[0].area];
	CHECK(tristram.name == "Uber Tristram");
	CHECK(tristram.act == 5);
	CHECK(tristram.search == "uber tristram act 5 pandemonium");
	CHECK(NamesIn(book, tristram, Normal) == std::vector<std::string>({ "Pandemonium Diablo" }));
}

TEST_CASE("A super unique is its monster three levels up, with more life and what its modifiers add") {
	Book book = Read({
		With(Mon("fallenshaman1", 58, "Fallen Shaman"), { { "Level", "2" }, { "minHP", "100" },
			{ "maxHP", "100" }, { "MinHP(N)", "100" }, { "MaxHP(N)", "100" }, { "MinHP(H)", "100" },
			{ "MaxHP(H)", "100" }, { "ResFi", "25" }, { "ResFi(N)", "30" }, { "ResFi(H)", "50" } }),
		Mon("megademon3", 362, "Venom Lord"),
	}, {
		With(Zone(3, "Cold Plains", 0, 2, 40, 70), { { "mon1", "fallenshaman1" },
			{ "nmon1", "fallenshaman1" } }),
	}, {
		With(Unique("Bishibosh", 0, "Bishibosh", "fallenshaman1"), { { "Mod1", "8" }, { "Mod2", "9" } }),
		With(Unique("Winged Death", 32, "Darkwing", "megademon3"), { { "Mod1", "5" } }),
	});

	// One the maps place nowhere is one the game never uses, and neither it
	// nor a monster only it would bring is in the book.
	REQUIRE(book.monsters.size() == 2);
	const Monster& bishibosh = book.monsters[0];
	CHECK(bishibosh.name == "Bishibosh");
	CHECK(bishibosh.kind == SuperUnique);
	CHECK(bishibosh.superUnique == 0);
	CHECK(bishibosh.variantOf == PlaceOf(book, "Fallen Shaman"));
	CHECK(bishibosh.modifiers == std::vector<std::string>({ "Magic Resistant", "Fire Enchanted" }));
	CHECK(bishibosh.search == "bishibosh super unique");

	const Sighting* seen = bishibosh.In(Normal, 0);
	REQUIRE(seen);
	CHECK(seen->level == 5);
	CHECK(seen->life == Range(80, 80));
	seen = bishibosh.In(Nightmare, 0);
	REQUIRE(seen);
	CHECK(seen->level == 43);
	CHECK(seen->life == Range(12000, 12000));
	seen = bishibosh.In(Hell, 0);
	REQUIRE(seen);
	CHECK(seen->level == 73);
	CHECK(seen->life == Range(140000, 140000));

	CHECK(bishibosh.forms[Normal].resists[Fire] == 140);
	CHECK(bishibosh.forms[Normal].resists[Cold] == 40);
	CHECK(bishibosh.forms[Normal].resists[Lightning] == 40);
	CHECK(bishibosh.forms[Normal].resists[Poison] == 0);
	CHECK(bishibosh.forms[Hell].resists[Fire] == 165);
	CHECK(bishibosh.forms[Normal].ImmuneTo(Fire));

	// What an area counts as immune is its base monsters alone.
	CHECK(book.areas[0].forms[Normal].immune[Fire] == 0);
	CHECK(NamesIn(book, book.areas[0], Hell) ==
		std::vector<std::string>({ "Bishibosh", "Fallen Shaman" }));
	CHECK(Named(book, "Fallen Shaman").variantOf == -1);
}

TEST_CASE("A super unique called what its monster is called is that monster, as a boss") {
	Book book = Read({
		With(Mon("griswold", 365, "Griswold"), { { "boss", "1" }, { "Level", "5" },
			{ "Level(N)", "39" }, { "Level(H)", "84" }, { "minHP", "100" }, { "maxHP", "100" },
			{ "lUndead", "1" } }),
		With(Mon("smith", 402, "The Smith"), { { "Level", "10" }, { "minHP", "100" },
			{ "maxHP", "100" }, { "MinHP(N)", "100" }, { "MaxHP(N)", "100" } }),
	}, {
		Zone(28, "Barracks", 0, 9, 40, 70),
		Zone(38, "Tristram", 0, 6, 39, 76),
	}, {
		With(Unique("Griswold", 5, "Griswold", "griswold"), { { "Mod1", "7" } }),
		With(Unique("The Smith", 20, "The Smith", "smith"), { { "Mod1", "5" } }),
	});
	REQUIRE(book.monsters.size() == 2);

	// Three levels up, but a boss already has the life it is to have.
	const Monster& griswold = Named(book, "Griswold");
	CHECK(griswold.kind == Boss);
	CHECK(griswold.superUnique == 5);
	CHECK(griswold.variantOf == -1);
	CHECK(griswold.undead);
	CHECK(griswold.modifiers == std::vector<std::string>({ "Cursed" }));
	CHECK(griswold.forms[Normal].level == Range(8, 8));
	CHECK(griswold.forms[Normal].life == Range(50, 50));
	CHECK(griswold.forms[Hell].level == Range(87, 87));

	// One that is no boss by the tables is as strong as where it stands.
	const Monster& smith = Named(book, "The Smith");
	CHECK(smith.kind == Boss);
	CHECK(smith.forms[Normal].level == Range(13, 13));
	CHECK(smith.forms[Normal].life == Range(400, 400));
	CHECK(smith.forms[Nightmare].level == Range(43, 43));
	CHECK(smith.forms[Nightmare].life == Range(12000, 12000));
	CHECK(NamesIn(book, book.areas[0], Normal) == std::vector<std::string>({ "The Smith" }));
}

TEST_CASE("An area holds what its lists spawn at each difficulty and what those bring") {
	Book book = Read({
		Mon("fallen1", 19, "Fallen"),
		With(Mon("fallenshaman1", 58, "Fallen Shaman"), { { "spawn", "fallen1" } }),
		With(Mon("zombie1", 5, "Zombie"), { { "ResCo(H)", "100" }, { "ResPo(H)", "120" } }),
		With(Mon("skeleton1", 0, "Skeleton"), { { "ResCo(H)", "99" } }),
		With(Mon("willowisp7", 641, "Burning Soul"), { { "ResLi", "100" }, { "ResLi(N)", "100" },
			{ "ResLi(H)", "100" } }),
		With(Mon("akara", 148, "Akara"), { { "npc", "1" } }),
		With(Mon("necroskeleton", 363, "Skeleton"), { { "Align", "1" } }),
		With(Mon("dummy1", 402, "Dummy"), {}),
		With(Mon("unused", 400, "Unused"), { { "enabled", "" } }),
	}, {
		Zone(1, "Rogue Encampment", 0, 0, 0, 0),
		With(Zone(2, "Blood Moor", 0, 1, 36, 67), { { "mon1", "fallenshaman1" }, { "mon2", "akara" },
			{ "mon3", "dummy1" }, { "mon4", "unused" }, { "mon5", "necroskeleton" },
			{ "umon1", "zombie1" }, { "nmon1", "zombie1" }, { "nmon2", "skeleton1" },
			{ "nmon3", "willowisp7" } }),
	});
	REQUIRE(book.areas.size() == 2);

	// A town is an area nothing is fought in.
	const Area& town = book.areas[0];
	CHECK(town.name == "Rogue Encampment");
	CHECK(town.act == 1);
	CHECK(town.forms[Hell].level == 0);
	CHECK(town.forms[Hell].monsters.empty());

	// Normal spawns its own list and what it picks its uniques from; the
	// shaman brings the Fallen it raises. Whatever a player does not fight is
	// left out though the list names it.
	const Area& moor = book.areas[1];
	CHECK(NamesIn(book, moor, Normal) ==
		std::vector<std::string>({ "Fallen", "Fallen Shaman", "Zombie" }));
	CHECK(NamesIn(book, moor, Nightmare) ==
		std::vector<std::string>({ "Burning Soul", "Skeleton", "Zombie" }));
	CHECK(moor.forms[Hell].level == 67);
	CHECK(moor.search == "blood moor act 1");

	// How many of its monsters nothing of an element gets through.
	CHECK(moor.forms[Normal].immune[Cold] == 0);
	CHECK(moor.forms[Nightmare].immune[Lightning] == 1);
	CHECK(moor.forms[Hell].immune[Cold] == 1);
	CHECK(moor.forms[Hell].immune[Poison] == 1);
	CHECK(moor.forms[Hell].immune[Lightning] == 1);
	CHECK(moor.forms[Hell].immune[Fire] == 0);

	// A monster only the harder difficulties spawn is found nowhere in Normal.
	const Monster& soul = Named(book, "Burning Soul");
	CHECK(soul.forms[Normal].found.empty());
	CHECK(soul.forms[Hell].found.size() == 1);
	CHECK(book.monsters.size() == 5);
}

TEST_CASE("The rows of an area that are one place to a player are one area") {
	Book book = Read({ Mon("unraveler3", 103, "Guardian"), Mon("mummy2", 97, "Decayed") }, {
		Zone(109, "Harrogath", 4, 0, 0, 0),
		With(Zone(66, "Tal Rasha's Tomb", 1, 17, 49, 80), { { "mon1", "mummy2" } }),
		With(Zone(67, "Tal Rasha's Tomb", 1, 17, 49, 80), { { "mon1", "mummy2" } }),
		With(Zone(68, "Tal Rasha's Tomb", 1, 17, 49, 81), { { "mon1", "mummy2" } }),
		Zone(40, "Lut Gholein", 1, 0, 0, 0),
		Zone(0, "Null", 0, 0, 0, 0),
		{ { "LevelName", "Expansion" } },
	}, {
		Unique("Ancient Kaa the Soulless", 19, "Ancient Kaa the Soulless", "unraveler3"),
	});

	// By act, and within one as the game numbers them. The tomb that is
	// stronger than the others is an area of its own.
	REQUIRE(book.areas.size() == 4);
	CHECK(book.areas[0].name == "Lut Gholein");
	CHECK(book.areas[1].name == "Tal Rasha's Tomb");
	CHECK(book.areas[1].rows == std::vector<unsigned int>({ 66, 67 }));
	CHECK(book.areas[2].rows == std::vector<unsigned int>({ 68 }));
	CHECK(book.areas[3].name == "Harrogath");
	CHECK(book.areas[3].act == 5);

	// A super unique is in every area the maps may put it in, with the
	// monster it is one of.
	CHECK(NamesIn(book, book.areas[1], Normal) ==
		std::vector<std::string>({ "Ancient Kaa the Soulless", "Decayed", "Guardian" }));
	const Monster& kaa = Named(book, "Ancient Kaa the Soulless");
	CHECK(kaa.forms[Normal].found.size() == 2);
	CHECK(kaa.forms[Hell].level == Range(83, 84));
}

TEST_CASE("Rows that are the same monster are one, and a shared name is told apart") {
	Book book = Read({
		Mon("willowisp3", 120, "Burning Soul"),
		Mon("willowisp7", 641, "Burning Soul"),
		With(Mon("willowisp8", 733, "Burning Soul"), { { "Level", "9" } }),
		Mon("skmage_fire1", 383, "Returned Mage"),
		Mon("skmage_cold1", 379, "Returned Mage"),
	}, {
		With(Zone(2, "Blood Moor", 0, 1, 36, 67), { { "mon1", "willowisp8" }, { "mon2", "willowisp7" },
			{ "mon3", "willowisp3" }, { "mon4", "skmage_fire1" }, { "mon5", "skmage_cold1" } }),
	});
	REQUIRE(book.monsters.size() == 4);

	// By name, and the weaker first where two are called the same.
	CHECK(book.monsters[0].name == "Burning Soul");
	CHECK(book.monsters[0].rows == std::vector<unsigned int>({ 120, 641 }));
	CHECK(book.monsters[1].name == "Burning Soul");
	CHECK(book.monsters[1].rows == std::vector<unsigned int>({ 733 }));
	CHECK(book.monsters[1].forms[Normal].level == Range(9, 9));

	// The mages the game calls the same go by what they cast.
	CHECK(book.monsters[2].name == "Returned Mage (Cold)");
	CHECK(book.monsters[3].name == "Returned Mage (Fire)");
	CHECK(book.monsters[3].search == "returned mage (fire)");
}

TEST_CASE("What a monster is drawn from is read out of both of its tables") {
	Book book = Read({
		With(Mon("fallen2", 20, "Carver"), { { "TransLvl", "1" }, { "MonStatsEx", "Fallen2" } }),
		With(Mon("zombie1", 5, "Zombie"), { { "Code", "ZM" }, { "MonStatsEx", "missing" } }),
	}, {
		With(Zone(2, "Blood Moor", 0, 1, 36, 67), { { "mon1", "fallen2" }, { "mon2", "zombie1" } }),
	}, {}, {
		// A list is in quotes in the table, as the spreadsheet it was kept in wrote it.
		{ { "Id", "fallen2" }, { "BaseW", "1hs" }, { "TR", "1" }, { "TRv", "\"lit,med\"" },
			{ "RH", "1" }, { "RHv", "nil" }, { "HD", "0" }, { "HDv", "lit" }, { "S1", "1" },
			{ "S1v", " hvy " } },
	});

	const Drawing::Sprite::Look& carver = Named(book, "Carver").look;
	CHECK(carver.token == "FA");
	CHECK(carver.weaponClass == "1hs");
	CHECK(carver.paletteShift == 3);
	// The first of what it may wear of each part it has.
	CHECK(carver.variants[0] == "");		// HD, which it has none of
	CHECK(carver.variants[1] == "lit");		// TR
	CHECK(carver.variants[5] == "");		// RH, which is worn bare
	CHECK(carver.variants[8] == "hvy");		// S1

	// A monster the second table has no row for fights bare handed.
	const Drawing::Sprite::Look& zombie = Named(book, "Zombie").look;
	CHECK(zombie.token == "ZM");
	CHECK(zombie.weaponClass == "hth");
	CHECK(zombie.paletteShift == 2);
}
