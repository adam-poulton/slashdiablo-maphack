#include "AreaArt.h"
#include <map>
#include <set>
#include "../../Drawing/Atoms/UnitSprite/Cof.h"
#include "../../TextTable.h"

namespace AreaArt {

using Drawing::Sprite::ComponentCount;
using Drawing::Sprite::ComponentNames;

namespace {

const int ListSlots = 25;		// monsters an area can list in each of its lists

const char* const Modes[] = { "DT", "NU", "WL", "GH", "A1", "A2", "BL", "SC", "S1", "S2", "S3",
	"S4", "DD", "KB", "SQ", "RN" };

// Monsters no table places: the game's server puts them down itself, the
// tentacles in the water of act 3 and the rest across the siege of act 5.
struct ServerPlaced {
	int act;
	const char* monster;
};

const ServerPlaced ServerPlaces[] = {
	{ 3, "tentacle1" }, { 3, "tentaclehead1" },
	{ 5, "barricadedoor1" }, { 5, "barricadedoor2" }, { 5, "barricadewall1" },
	{ 5, "barricadewall2" }, { 5, "barricadetower" }, { 5, "prisondoor" },
};

// What a monster is drawn from, or nothing where it has no look of its own.
struct Look {
	std::string token;			// names its folder and its files
	std::string weaponClass;	// names its .cof files
	std::vector<std::string> variants[ComponentCount];	// that each part comes in
};

typedef std::set<unsigned int> Monsters;

struct Area {
	int act;					// from 1
	Monsters normal, later;		// in Normal, and in Nightmare and Hell
};

std::vector<Look> looks;			// a row of monstats.txt each
std::map<unsigned int, Area> areas;
std::map<int, Monsters> placed;		// by act

typedef std::map<std::string, unsigned int> Rows;

Rows RowsBy(const TextTable& table, const std::string& column) {
	Rows rows;
	for (size_t row = 0; row < table.Rows(); row++) {
		const std::string id = TextTable::Lower(table.Cell(row, column));
		if (!id.empty())
			rows.emplace(id, (unsigned int)row);
	}
	return rows;
}

// The words of a cell that lists several, as in "lit,med,hvy".
std::vector<std::string> Words(const std::string& cell) {
	std::vector<std::string> words;
	std::string word;
	for (char c : cell + ",") {
		if (c == ',') {
			if (!word.empty() && word != "nil")
				words.push_back(word);
			word.clear();
		} else if (c != ' ' && c != '"') {
			word += c;
		}
	}
	return words;
}

// Adds a monster by its name with those that come with it, each once.
void Add(const TextTable& monStats, const Rows& rows, const std::string& name, Monsters& to) {
	Rows::const_iterator monster = rows.find(TextTable::Lower(name));
	if (monster == rows.end() || !to.insert(monster->second).second)
		return;
	for (const char* column : { "minion1", "minion2", "spawn" })
		Add(monStats, rows, monStats.Cell(monster->second, column), to);
}

}  // namespace

void SetTables(const Tables& tables) {
	const TextTable monStats(tables.monStats);
	const Rows monsters = RowsBy(monStats, "id");

	const TextTable monStats2(tables.monStats2);
	const Rows lookRows = RowsBy(monStats2, "id");
	looks.assign(monStats.Rows(), Look());
	for (size_t row = 0; row < monStats.Rows(); row++) {
		Rows::const_iterator from = lookRows.find(TextTable::Lower(monStats.Cell(row, "monstatsex")));
		if (from == lookRows.end())
			continue;
		looks[row].token = monStats.Cell(row, "code");
		looks[row].weaponClass = monStats2.Cell(from->second, "basew");
		for (unsigned int part = 0; part < ComponentCount; part++)
			looks[row].variants[part] = Words(monStats2.Cell(from->second,
				TextTable::Lower(ComponentNames[part]) + "v"));
	}

	const TextTable levels(tables.levels);
	areas.clear();
	for (size_t row = 0; row < levels.Rows(); row++) {
		unsigned int id;
		if (!levels.Number(row, "id", id))
			continue;
		Area& area = areas[id];
		area.act = levels.Int(row, "act") + 1;
		for (int i = 1; i <= ListSlots; i++) {
			const std::string slot = std::to_string(i);
			Add(monStats, monsters, levels.Cell(row, "mon" + slot), area.normal);
			Add(monStats, monsters, levels.Cell(row, "umon" + slot), area.normal);
			Add(monStats, monsters, levels.Cell(row, "nmon" + slot), area.later);
			Add(monStats, monsters, levels.Cell(row, "umon" + slot), area.later);
		}
	}

	const TextTable superUniques(tables.superUniques);
	const Rows uniques = RowsBy(superUniques, "superunique");
	const TextTable monPreset(tables.monPreset);
	placed.clear();
	for (size_t row = 0; row < monPreset.Rows(); row++) {
		std::string name = TextTable::Lower(monPreset.Cell(row, "place"));
		Rows::const_iterator unique = uniques.find(name);
		if (unique != uniques.end())
			name = superUniques.Cell(unique->second, "class");
		Add(monStats, monsters, name, placed[monPreset.Int(row, "act")]);
	}
	for (const ServerPlaced& place : ServerPlaces)
		Add(monStats, monsters, place.monster, placed[place.act]);
}

std::vector<unsigned int> InArea(unsigned int area, bool normal) {
	std::map<unsigned int, Area>::const_iterator found = areas.find(area);
	if (found == areas.end())
		return std::vector<unsigned int>();
	const Monsters& monsters = normal ? found->second.normal : found->second.later;
	return std::vector<unsigned int>(monsters.begin(), monsters.end());
}

std::vector<unsigned int> PlacedInActOf(unsigned int area) {
	std::map<unsigned int, Area>::const_iterator found = areas.find(area);
	if (found == areas.end())
		return std::vector<unsigned int>();
	std::map<int, Monsters>::const_iterator monsters = placed.find(found->second.act);
	if (monsters == placed.end())
		return std::vector<unsigned int>();
	return std::vector<unsigned int>(monsters->second.begin(), monsters->second.end());
}

std::vector<std::string> PicturesOf(unsigned int monster, const FileReader& read) {
	std::vector<std::string> pictures;
	if (monster >= looks.size() || looks[monster].token.empty())
		return pictures;
	const Look& look = looks[monster];
	const std::string folder = "data\\global\\monsters\\" + look.token + "\\";

	std::vector<uint8_t> bytes;
	read(folder + "cof\\palshift.dat", bytes);
	for (const char* mode : Modes) {
		Drawing::Sprite::Cof cof;
		if (!read(folder + "cof\\" + look.token + mode + look.weaponClass + ".cof", bytes) ||
				!Drawing::Sprite::ParseCof(bytes.data(), bytes.size(), cof))
			continue;
		for (const Drawing::Sprite::CofLayer& layer : cof.layers) {
			const std::string part = ComponentNames[layer.component];
			for (const std::string& variant : look.variants[layer.component])
				pictures.push_back(folder + part + "\\" + look.token + part + variant + mode +
					layer.weaponClass + ".dcc");
		}
	}
	return pictures;
}

}
