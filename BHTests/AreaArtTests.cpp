#include "doctest.h"
#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "Modules/GameLoad/AreaArt.h"

/*
 * Which files the monsters of an area are drawn from, told from tables written
 * here with only the columns that are read.
 */

namespace {

typedef std::vector<std::string> Names;

const Names Monsters = { "imp1", "imp2", "ogre", "whelp", "tower", "tentacle1", "tentaclehead1",
	"ghost" };

void SetTables() {
	AreaArt::Tables tables;
	tables.monStats =
		"Id\tMonStatsEx\tCode\tminion1\tminion2\tspawn\r\n"
		"imp1\timp1\tIP\t\t\t\r\n"
		"imp2\timp1\tIP\t\t\t\r\n"
		"ogre\togre\tOG\timp1\twhelp\t\r\n"
		"whelp\togre\tOG\t\t\togre\r\n"		// each comes with the other
		"tower\ttower\tTW\t\t\t\r\n"
		"tentacle1\ttower\tTN\t\t\t\r\n"
		"tentaclehead1\ttower\tTE\t\t\t\r\n"
		"ghost\tnosuchlook\tGH\t\t\t\r\n";
	tables.monStats2 =
		"Id\tBaseW\tHDv\tTRv\tRav\tS1v\r\n"
		"imp1\tHTH\tlit\t\"lit,med\"\tnil\t\r\n"
		"ogre\t1HS\t\thvy\taxe, swd\tlit\r\n"
		"tower\tHTH\t\tlit\t\t\r\n";
	tables.levels =
		"Name\tId\tAct\tmon1\tmon2\tnmon1\tnmon10\tumon1\r\n"
		"Null\t0\t0\t\t\t\t\t\r\n"
		"Moor\t2\t0\timp1\t\timp2\ttower\tnobody\r\n"
		"River\t76\t2\t\t\t\t\togre\r\n"
		"Expansion\t\t\t\t\t\t\t\r\n";
	tables.superUniques =
		"Superunique\tClass\r\n"
		"The Butcher\togre\r\n";
	tables.monPreset =
		"Act\tPlace\r\n"
		"1\ttower\r\n"
		"1\tplace_champion\r\n"
		"1\tThe Butcher\r\n"
		"3\timp2\r\n";
	AreaArt::SetTables(tables);
}

Names Named(const std::vector<unsigned int>& rows) {
	Names names;
	for (unsigned int row : rows)
		names.push_back(Monsters.at(row));
	return names;
}

// A .cof of one frame, seen from one side, with these parts and what each is
// held as.
std::vector<uint8_t> Cof(const std::vector<std::pair<uint8_t, std::string>>& layers) {
	std::vector<uint8_t> cof(28, 0);
	cof[0] = (uint8_t)layers.size();
	cof[1] = 1;
	cof[2] = 1;
	for (const std::pair<uint8_t, std::string>& layer : layers) {
		const uint8_t head[5] = { layer.first, 0, 0, 0, 0 };
		cof.insert(cof.end(), head, head + 5);
		cof.insert(cof.end(), layer.second.begin(), layer.second.end());
		cof.push_back(0);
	}
	cof.push_back(0);
	for (const std::pair<uint8_t, std::string>& layer : layers)
		cof.push_back(layer.first);
	return cof;
}

const uint8_t HD = 0, TR = 1, RA = 3, S1 = 8;

// Files by their path, and which were asked for.
struct Disk {
	std::map<std::string, std::vector<uint8_t>> files;
	std::set<std::string> asked;

	Names PicturesOf(unsigned int monster) {
		return AreaArt::PicturesOf(monster, [this](const std::string& path, std::vector<uint8_t>& bytes) {
			asked.insert(path);
			if (!files.count(path))
				return false;
			bytes = files[path];
			return true;
		});
	}
};

}  // namespace

TEST_CASE("An area's monsters are those its lists give, and those that come with them") {
	SetTables();
	CHECK(Named(AreaArt::InArea(2, true)) == Names{ "imp1" });
	CHECK(Named(AreaArt::InArea(2, false)) == Names{ "imp2", "tower" });
	// One that is only ever a unique is there at every difficulty.
	const Names ogres = { "imp1", "ogre", "whelp" };
	CHECK(Named(AreaArt::InArea(76, true)) == ogres);
	CHECK(Named(AreaArt::InArea(76, false)) == ogres);
	CHECK(AreaArt::InArea(0, true).empty());
	CHECK(AreaArt::InArea(500, true).empty());
}

TEST_CASE("What is placed in an act is told from any area of it") {
	SetTables();
	CHECK(Named(AreaArt::PlacedInActOf(2)) == Names{ "imp1", "ogre", "whelp", "tower" });
	CHECK(Named(AreaArt::PlacedInActOf(76)) == Names{ "imp2", "tentacle1", "tentaclehead1" });
	CHECK(AreaArt::PlacedInActOf(500).empty());
}

TEST_CASE("A monster's pictures are each variant of each part its animations have") {
	SetTables();
	Disk disk;
	disk.files["data\\global\\monsters\\IP\\cof\\IPNUHTH.cof"] = Cof({ { HD, "HTH" }, { TR, "HTH" } });
	disk.files["data\\global\\monsters\\IP\\cof\\IPA1HTH.cof"] = Cof({ { TR, "1HS" }, { RA, "HTH" }, { S1, "HTH" } });
	CHECK(disk.PicturesOf(0) == Names{
		"data\\global\\monsters\\IP\\HD\\IPHDlitNUHTH.dcc",
		"data\\global\\monsters\\IP\\TR\\IPTRlitNUHTH.dcc",
		"data\\global\\monsters\\IP\\TR\\IPTRmedNUHTH.dcc",
		"data\\global\\monsters\\IP\\TR\\IPTRlitA11HS.dcc",
		"data\\global\\monsters\\IP\\TR\\IPTRmedA11HS.dcc",
	});
	CHECK(disk.asked.count("data\\global\\monsters\\IP\\cof\\palshift.dat") == 1);
	CHECK(disk.asked.size() == 17);

	disk.files["data\\global\\monsters\\OG\\cof\\OGDD1HS.cof"] = Cof({ { RA, "1HS" } });
	CHECK(disk.PicturesOf(2) == Names{
		"data\\global\\monsters\\OG\\RA\\OGRAaxeDD1HS.dcc",
		"data\\global\\monsters\\OG\\RA\\OGRAswdDD1HS.dcc",
	});
}

TEST_CASE("A monster with no look, no files or a .cof that is wrong has no pictures") {
	SetTables();
	Disk disk;
	CHECK(disk.PicturesOf(7).empty());
	CHECK(disk.PicturesOf(500).empty());
	CHECK(disk.asked.empty());
	CHECK(disk.PicturesOf(0).empty());

	std::vector<uint8_t> cut = Cof({ { TR, "HTH" } });
	cut.pop_back();
	disk.files["data\\global\\monsters\\IP\\cof\\IPNUHTH.cof"] = cut;
	CHECK(disk.PicturesOf(0).empty());
}
