#include "Bestiary.h"
#include <algorithm>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include "../StatDescriptions.h"
#include "../TextTable.h"
#include "MonsterSpells.h"

namespace Bestiary {

const char* const ElementNames[ElementCount] = { "Fire", "Cold", "Lightning", "Poison", "Magic",
	"Physical" };
const char* const DifficultyNames[DifficultyCount] = { "Normal", "Nightmare", "Hell" };
const char* const KindNames[KindCount] = { "Boss", "Super unique", "Monster" };

namespace {

// What a column of a difficulty is named after the column of Normal.
const char* const DifficultySuffix[DifficultyCount] = { "", "(n)", "(h)" };

const char* const ResistColumns[ElementCount] = { "resfi", "resco", "resli", "respo", "resma",
	"resdm" };

const int ListSlots = 10;		// monsters an area lists in each of its lists
const int ModifierSlots = 3;	// modifiers a super unique is given
const int SkillSlots = 8;		// skills a monster is given
const int AddedSlots = 3;		// elements a monster's attacks are given

// A missile carries all of its owner's attack at this share, and a missile a
// monster fires of itself is of this level before what the difficulty adds.
const int WholeShare = 128;
const int MissileLevel = 1;

// The attack an element is added to, by what monstats.txt calls the attack.
const char* const AttackModes[AttackCount] = { "a1", "a2" };

// The missiles a monster fires of itself other than in its attacks.
const char* const SpellMissiles[] = { "misss1", "misss2", "misss3", "misss4", "missc", "misssq" };

// What an element an attack adds is called in monstats.txt. The others the
// table has, which drain or stun, are not damage.
struct AddedElement {
	const char* code;
	int element;
};

const AddedElement AddedElements[] = {
	{ "fire", Fire }, { "cold", Cold }, { "ltng", Lightning }, { "pois", Poison },
	{ "mag", Magic }, { "rand", AnyElement },
};

// A unique monster is this many levels above the monster it is one of, and
// has this many times its life and is worth this many times its experience
// unless that monster is a boss already.
const int UniqueLevels = 3;
const int UniqueLife[DifficultyCount] = { 4, 3, 2 };
const int UniqueExperience = 5;

// What each player after the first adds to a figure, as a share of it.
const int LifePerPlayer = 2;
const int ExperiencePerPlayer = 2;
const int DamagePerPlayer = 16;	// above Normal only

int Players(int players) {
	return (std::max)(1, (std::min)(players, MostPlayers));
}

// A figure with one part in so many added for each player after the first.
Range WithPlayers(const Range& alone, int players, int parts) {
	const long long share = parts + Players(players) - 1;
	return Range((int)(alone.low * share / parts), (int)(alone.high * share / parts));
}

// The row of a palshift.dat a monster's colours are taken through, from the
// number monstats.txt gives its colouring.
const int FirstPaletteShift = 2;

const char* const DefaultWeaponClass = "hth";

// What a unique monster's modifiers are called and add to its resistances, by
// the number monumod.txt gives each. The game holds both in code.
struct Modifier {
	int id;
	const char* name;
	int resists[ElementCount];
};

const Modifier Modifiers[] = {
	{ 5, "Extra Strong", { 0, 0, 0, 0, 0, 0 } },
	{ 6, "Extra Fast", { 0, 0, 0, 0, 0, 0 } },
	{ 7, "Cursed", { 0, 0, 0, 0, 0, 0 } },
	{ 8, "Magic Resistant", { 40, 40, 40, 0, 0, 0 } },
	{ 9, "Fire Enchanted", { 75, 0, 0, 0, 0, 0 } },
	{ 17, "Lightning Enchanted", { 0, 0, 75, 0, 0, 0 } },
	{ 18, "Cold Enchanted", { 0, 75, 0, 0, 0, 0 } },
	{ 23, "Poison Enchanted", { 0, 0, 0, 75, 0, 0 } },
	{ 25, "Mana Burn", { 0, 0, 0, 0, 20, 0 } },
	{ 26, "Teleportation", { 0, 0, 0, 0, 0, 0 } },
	{ 27, "Spectral Hit", { 20, 20, 20, 0, 0, 0 } },
	{ 28, "Stone Skin", { 0, 0, 0, 0, 0, 50 } },
	{ 29, "Multiple Shots", { 0, 0, 0, 0, 0, 0 } },
	{ 30, "Aura Enchanted", { 0, 0, 0, 0, 0, 0 } },
};

const Modifier* FindModifier(int id) {
	for (const Modifier& modifier : Modifiers)
		if (modifier.id == id)
			return &modifier;
	return NULL;
}

const int MostPlaces = 7;

// Where the maps put a monster: the levels.txt rows of the areas, zero ended.
struct Placement {
	const char* who;
	unsigned int levels[MostPlaces + 1];
};

// By the name superuniques.txt keys each with. One the maps place nowhere is
// one the game never uses, and is left out of the book.
const Placement SuperUniquePlaces[] = {
	{ "bishibosh", { 3 } },
	{ "bonebreak", { 18 } },
	{ "coldcrow", { 9 } },
	{ "rakanishu", { 4 } },
	{ "treehead woodfist", { 5 } },
	{ "griswold", { 38 } },
	{ "the countess", { 25 } },
	{ "pitspawn fouldog", { 30 } },
	{ "flamespike the crawler", { 32 } },
	{ "boneash", { 33 } },
	{ "radament", { 49 } },
	{ "bloodwitch the wild", { 60 } },
	{ "fangskin", { 61 } },
	{ "beetleburst", { 43 } },
	{ "leatherarm", { 59 } },
	{ "coldworm the burrower", { 64 } },
	{ "fire eye", { 54 } },
	{ "dark elder", { 44 } },
	{ "the summoner", { 74 } },
	{ "ancient kaa the soulless", { 66, 67, 68, 69, 70, 71, 72 } },
	{ "the smith", { 28 } },
	{ "web mage the burning", { 85 } },
	{ "witch doctor endugu", { 91 } },
	{ "stormtree", { 79 } },
	{ "sarina the battlemaid", { 94 } },
	{ "icehawk riftwing", { 92 } },
	{ "ismail vilehand", { 83 } },
	{ "geleb flamefinger", { 83 } },
	{ "toorc icefist", { 83 } },
	{ "bremm sparkfist", { 102 } },
	{ "wyand voidfinger", { 102 } },
	{ "maffer dragonhand", { 102 } },
	{ "infector of souls", { 108 } },
	{ "lord de seis", { 108 } },
	{ "grand vizier of chaos", { 108 } },
	{ "the cow king", { 39 } },
	{ "corpsefire", { 8 } },
	{ "the feature creep", { 107 } },
	{ "siege boss", { 110 } },
	{ "ancient barbarian 1", { 120 } },
	{ "ancient barbarian 2", { 120 } },
	{ "ancient barbarian 3", { 120 } },
	{ "bonesaw breaker", { 115 } },
	{ "dac farren", { 110 } },
	{ "megaflow rectifier", { 111 } },
	{ "eyeback unleashed", { 111 } },
	{ "threash socket", { 112 } },
	{ "pindleskin", { 121 } },
	{ "snapchip shatter", { 119 } },
	{ "sharp tooth sayer", { 111 } },
	{ "frozenstein", { 114 } },
	{ "nihlathak boss", { 124 } },
	{ "baal subject 1", { 131 } },
	{ "baal subject 2", { 131 } },
	{ "baal subject 3", { 131 } },
	{ "baal subject 4", { 131 } },
	{ "baal subject 5", { 131 } },
};

// The monsters there is one of, by the Id monstats.txt keys each with: where
// it stands, what it is called where the table's own name is another
// monster's, and what else it is searched for by.
struct BossPlace {
	Placement place;
	const char* name;		// NULL for the table's own
	const char* search;		// NULL for nothing more
};

const BossPlace BossPlaces[] = {
	{ { "bloodraven", { 17 } }, NULL, NULL },
	{ { "andariel", { 37 } }, NULL, "act boss" },
	{ { "duriel", { 73 } }, NULL, "act boss" },
	{ { "mephisto", { 102 } }, NULL, "act boss" },
	{ { "izual", { 105 } }, NULL, NULL },
	{ { "diablo", { 108 } }, NULL, "act boss" },
	{ { "baalcrab", { 132 } }, NULL, "act boss" },
	{ { "diabloclone", { 0 } }, "Diablo Clone", "uber diablo" },
	{ { "uberandariel", { 133 } }, NULL, "uber andariel pandemonium" },
	{ { "uberduriel", { 134 } }, "Uber Duriel", "pandemonium" },
	{ { "uberizual", { 135 } }, "Uber Izual", "pandemonium" },
	{ { "ubermephisto", { 136 } }, "Uber Mephisto", "pandemonium" },
	{ { "uberdiablo", { 136 } }, "Pandemonium Diablo", "uber" },
	{ { "uberbaal", { 136 } }, "Uber Baal", "pandemonium" },
};

// The areas the game names after another, by their levels.txt row.
struct AreaWords {
	unsigned int level;
	const char* name;		// NULL for the table's own
	const char* search;
};

const AreaWords AreaNames[] = {
	{ 133, NULL, "pandemonium uber" },
	{ 134, NULL, "pandemonium uber" },
	{ 135, NULL, "pandemonium uber" },
	{ 136, "Uber Tristram", "pandemonium" },
};

// The monsters the game calls the same though they attack with another element,
// by how monstats.txt starts the Id of each, and what tells them apart.
struct Qualifier {
	const char* id;
	const char* word;
};

const Qualifier Qualifiers[] = {
	{ "skmage_fire", "Fire" },
	{ "skmage_cold", "Cold" },
	{ "skmage_ltng", "Lightning" },
	{ "skmage_pois", "Poison" },
};

std::string Lower(const std::string& text) {
	return TextTable::Lower(text);
}

std::string Trimmed(const std::string& text) {
	size_t start = text.find_first_not_of(" \t");
	if (start == std::string::npos)
		return std::string();
	size_t end = text.find_last_not_of(" \t");
	return text.substr(start, end - start + 1);
}

// One row of monstats.txt.
struct Row {
	std::string id;
	unsigned int number;
	std::string name;
	bool fightable, boss, fixedLife, undead, demon;
	int level[DifficultyCount];
	Range life[DifficultyCount];		// percent of what its level gives, or itself where fixed
	Range damage[DifficultyCount][AttackCount];	// as its life is
	int experience[DifficultyCount];	// as its life is
	int resists[DifficultyCount][ElementCount];
	std::vector<std::string> spawns;	// the Ids of what it brings with it
	Drawing::Sprite::Look look;

	// An element its attacks add.
	struct Added {
		std::string mode;					// the attack, as the table calls it
		int element;
		int chance[DifficultyCount];
		Range damage[DifficultyCount];		// as its life is
	};
	std::vector<Added> added;
	std::string missiles[AttackCount];		// what each attack is made with, empty for its hands
	std::vector<std::string> spellMissiles;
	struct Skill {
		std::string name;
		int level;
	};
	std::vector<Skill> skills;
	std::string family, next;	// the first of its family and the one after it, by Id
	int place;					// how far into its family it is, from zero
	// Every cell the above are read from, for telling two rows apart.
	std::string arms;
};

// One row of levels.txt, and the rows of monstats.txt found there.
struct Zone {
	unsigned int id;
	std::string name, search;
	int act;
	int level[DifficultyCount];
	std::set<size_t> rows[DifficultyCount];
	std::vector<size_t> uniques;		// the drafts the maps put there
};

// A monster of the book before it has its place in it.
struct Draft {
	Monster monster;
	size_t row;				// what its numbers are read from
	bool unique;
	int modifiers[ModifierSlots];
	int variantRow;			// the row a super unique is one of, or -1
};

struct Reader {
	std::vector<Row> rows;
	std::map<std::string, size_t> rowById;
	std::vector<int> lifeByLevel[DifficultyCount], damageByLevel[DifficultyCount],
		experienceByLevel[DifficultyCount];
	std::vector<Zone> zones;
	std::map<unsigned int, size_t> zoneById;
	const Spells* spells;

	Reader() : spells(NULL) {};

	void ReadLevels(const std::string& text) {
		TextTable table(text);
		for (size_t at = 0; at < table.Rows(); at++) {
			unsigned int level = 0;
			if (!table.Number(at, "level", level))
				continue;
			for (int d = 0; d < DifficultyCount; d++) {
				if (lifeByLevel[d].size() <= level) {
					lifeByLevel[d].resize(level + 1, 0);
					damageByLevel[d].resize(level + 1, 0);
					experienceByLevel[d].resize(level + 1, 0);
				}
				lifeByLevel[d][level] = table.Int(at, std::string("l-hp") + DifficultySuffix[d]);
				damageByLevel[d][level] = table.Int(at, std::string("l-dm") + DifficultySuffix[d]);
				experienceByLevel[d][level] = table.Int(at, std::string("l-xp") + DifficultySuffix[d]);
			}
		}
	}

	void ReadMonsters(const std::string& monStats, const std::string& monStats2,
			const std::function<std::string(const std::string&)>& name) {
		TextTable looks(monStats2);
		std::map<std::string, size_t> lookById;
		for (size_t at = 0; at < looks.Rows(); at++)
			lookById.emplace(Lower(looks.Cell(at, "id")), at);

		TextTable table(monStats);
		for (size_t at = 0; at < table.Rows(); at++) {
			Row row;
			if (!table.Number(at, "hcidx", row.number))
				continue;
			row.id = Lower(table.Cell(at, "id"));
			std::string key = table.Cell(at, "namestr");
			row.name = name(key);
			// What a player fights: switched on, able to die, not a townsperson,
			// not on the player's side, and not one of the game's stand-ins,
			// which have no name of their own.
			row.fightable = table.Flag(at, "enabled") && table.Flag(at, "killable") &&
				!table.Flag(at, "npc") && !table.Flag(at, "align") && !key.empty() &&
				!row.name.empty() && Lower(row.name).compare("dummy") != 0;
			for (const Qualifier& qualifier : Qualifiers)
				if (!row.name.empty() && row.id.compare(0, strlen(qualifier.id), qualifier.id) == 0)
					row.name += std::string(" (") + qualifier.word + ")";
			row.boss = table.Flag(at, "boss");
			row.fixedLife = table.Flag(at, "noratio");
			row.undead = table.Flag(at, "lundead") || table.Flag(at, "hundead");
			row.demon = table.Flag(at, "demon");
			for (int d = 0; d < DifficultyCount; d++) {
				const std::string suffix = DifficultySuffix[d];
				row.level[d] = table.Int(at, "level" + suffix);
				row.life[d] = Range(table.Int(at, "minhp" + suffix), table.Int(at, "maxhp" + suffix));
				for (int attack = 0; attack < AttackCount; attack++) {
					const std::string column = "a" + std::to_string(attack + 1);
					row.damage[d][attack] = Range(table.Int(at, column + "mind" + suffix),
						table.Int(at, column + "maxd" + suffix));
				}
				row.experience[d] = table.Int(at, "exp" + suffix);
				for (int e = 0; e < ElementCount; e++)
					row.resists[d][e] = table.Int(at, ResistColumns[e] + suffix);
			}
			for (const char* column : { "minion1", "minion2", "spawn" }) {
				std::string spawn = Lower(Trimmed(table.Cell(at, column)));
				if (!spawn.empty())
					row.spawns.push_back(spawn);
			}
			ReadArms(table, at, row);

			row.look.token = table.Cell(at, "code");
			row.look.paletteShift = table.Int(at, "translvl") + FirstPaletteShift;
			row.look.weaponClass = DefaultWeaponClass;
			std::map<std::string, size_t>::const_iterator look =
				lookById.find(Lower(table.Cell(at, "monstatsex")));
			if (look != lookById.end()) {
				std::string weaponClass = Trimmed(looks.Cell(look->second, "basew"));
				if (!weaponClass.empty())
					row.look.weaponClass = weaponClass;
				for (unsigned int part = 0; part < Drawing::Sprite::ComponentCount; part++) {
					const std::string column = Lower(Drawing::Sprite::ComponentNames[part]);
					if (!looks.Flag(look->second, column))
						continue;
					// What it may wear of the part, of which the first is shown.
					std::string worn = looks.Cell(look->second, column + "v");
					worn = Trimmed(worn.substr(0, worn.find(',')));
					if (Lower(worn).compare("nil") != 0)
						row.look.variants[part] = worn;
				}
			}

			rowById.emplace(row.id, rows.size());
			rows.push_back(row);
		}

		// A family is a chain of rows, each naming the one after it.
		for (Row& row : rows) {
			std::map<std::string, size_t>::const_iterator at = rowById.find(row.family);
			for (size_t steps = 0; at != rowById.end() && steps < rows.size(); steps++) {
				if (&rows[at->second] == &row) {
					row.place = (int)steps;
					break;
				}
				at = rowById.find(rows[at->second].next);
			}
		}
	}

	// What a row attacks with beyond its hands.
	static void ReadArms(const TextTable& table, size_t at, Row& row) {
		std::string& arms = row.arms;
		const auto cell = [&](const std::string& column) {
			const std::string text = Lower(Trimmed(table.Cell(at, column)));
			arms += text + "|";
			return text;
		};

		// Not among what tells two rows apart: the same monster is in more
		// than one family where the table repeats it.
		row.family = Lower(Trimmed(table.Cell(at, "baseid")));
		row.next = Lower(Trimmed(table.Cell(at, "nextinclass")));
		row.place = 0;
		for (int attack = 0; attack < AttackCount; attack++)
			row.missiles[attack] = cell(std::string("miss") + AttackModes[attack]);
		for (const char* column : SpellMissiles) {
			const std::string missile = cell(column);
			if (!missile.empty())
				row.spellMissiles.push_back(missile);
		}
		for (int slot = 1; slot <= SkillSlots; slot++) {
			Row::Skill skill;
			skill.name = cell("skill" + std::to_string(slot));
			skill.level = std::atoi(cell("sk" + std::to_string(slot) + "lvl").c_str());
			if (!skill.name.empty() && skill.level > 0)
				row.skills.push_back(skill);
		}
		for (int slot = 1; slot <= AddedSlots; slot++) {
			const std::string column = "el" + std::to_string(slot);
			Row::Added added;
			added.mode = cell(column + "mode");
			const std::string code = cell(column + "type");
			added.element = NoElement;
			for (const AddedElement& known : AddedElements)
				if (code == known.code)
					added.element = known.element;
			for (int d = 0; d < DifficultyCount; d++) {
				const std::string suffix = DifficultySuffix[d];
				added.chance[d] = std::atoi(cell(column + "pct" + suffix).c_str());
				added.damage[d] = Range(std::atoi(cell(column + "mind" + suffix).c_str()),
					std::atoi(cell(column + "maxd" + suffix).c_str()));
			}
			if (!added.mode.empty() && added.element != NoElement)
				row.added.push_back(added);
		}
	}

	// The row an Id names where it is one a player fights.
	bool Fightable(const std::string& id, size_t& row) const {
		std::map<std::string, size_t>::const_iterator found = rowById.find(Lower(Trimmed(id)));
		if (found == rowById.end() || !rows[found->second].fightable)
			return false;
		row = found->second;
		return true;
	}

	void ReadZones(const std::string& text,
			const std::function<std::string(const std::string&)>& name) {
		// What Normal spawns of itself and what it picks its uniques from, then
		// the one list the other two difficulties share.
		const char* const lists[DifficultyCount][2] = { { "mon", "umon" }, { "nmon", NULL },
			{ "nmon", NULL } };

		TextTable table(text);
		for (size_t at = 0; at < table.Rows(); at++) {
			Zone zone;
			if (!table.Number(at, "id", zone.id) || zone.id == 0)
				continue;
			std::string key = table.Cell(at, "levelname");
			if (key.empty())
				continue;
			zone.name = name(key);
			if (zone.name.empty())
				zone.name = key;
			for (const AreaWords& words : AreaNames) {
				if (words.level != zone.id)
					continue;
				if (words.name)
					zone.name = words.name;
				zone.search = words.search;
			}
			zone.act = table.Int(at, "act") + 1;
			for (int d = 0; d < DifficultyCount; d++) {
				zone.level[d] = table.Int(at, "monlvl" + std::to_string(d + 1) + "ex");
				for (const char* list : lists[d]) {
					for (int slot = 1; list && slot <= ListSlots; slot++) {
						size_t row;
						if (Fightable(table.Cell(at, list + std::to_string(slot)), row))
							zone.rows[d].insert(row);
					}
				}
			}
			zoneById.emplace(zone.id, zones.size());
			zones.push_back(zone);
		}
	}

	// Puts a row in the areas the maps put it in, at every difficulty. False
	// where the tables have none of those areas.
	bool Place(const Placement& place, size_t row, int draft) {
		bool placed = false;
		for (int i = 0; i < MostPlaces && place.levels[i] != 0; i++) {
			std::map<unsigned int, size_t>::const_iterator found = zoneById.find(place.levels[i]);
			if (found == zoneById.end())
				continue;
			Zone& zone = zones[found->second];
			for (int d = 0; d < DifficultyCount; d++)
				zone.rows[d].insert(row);
			if (draft >= 0)
				zone.uniques.push_back((size_t)draft);
			placed = true;
		}
		return placed;
	}

	// With what the monsters of each area bring with them.
	void Spread() {
		for (Zone& zone : zones) {
			for (int d = 0; d < DifficultyCount; d++) {
				std::vector<size_t> left(zone.rows[d].begin(), zone.rows[d].end());
				while (!left.empty()) {
					const size_t from = left.back();
					left.pop_back();
					for (const std::string& spawn : rows[from].spawns) {
						size_t row;
						if (Fightable(spawn, row) && zone.rows[d].insert(row).second)
							left.push_back(row);
					}
				}
			}
		}
	}

	// What a row gives as a share of what its level does, at that level.
	static Range Scaled(const Row& row, const Range& share, const std::vector<int>& byLevel,
			int level) {
		if (row.fixedLife)
			return share;
		const long long each = level >= 0 && (size_t)level < byLevel.size() ? byLevel[level] : 0;
		return Range((int)(each * share.low / 100), (int)(each * share.high / 100));
	}

	// What a missile a monster fires of itself does at a difficulty.
	bool Missile(const std::string& name, int difficulty, Blow& blow) const {
		return spells && !name.empty() &&
			spells->OfMissile(name, MissileLevel + spells->Bonus(difficulty), blow);
	}

	static void Add(std::vector<Extra>& extras, const Extra& extra) {
		for (const Extra& held : extras)
			if (held.Like(extra) && held.damage == extra.damage)
				return;
		extras.push_back(extra);
	}

	// The two parts of what a missile does, as spells or as what an attack adds.
	static void AddBlow(std::vector<Extra>& extras, const Blow& blow, Extra::Kind kind, int attack) {
		Extra extra;
		extra.kind = kind;
		extra.attack = attack;
		if (blow.element != NoElement && blow.elemental.high > 0) {
			extra.element = blow.element;
			extra.damage = blow.elemental;
			extra.seconds = blow.seconds;
			Add(extras, extra);
		}
		// What an attack's missile does in life is counted with the attack.
		if (kind == Extra::Spell && blow.physical.high > 0) {
			extra.element = NoElement;
			extra.damage = blow.physical;
			extra.seconds = 0;
			Add(extras, extra);
		}
	}

	// What a row does beyond the damage of its attacks, at a level.
	std::vector<Extra> Extras(const Row& row, int difficulty, int level) const {
		std::vector<Extra> extras;
		for (const Row::Added& added : row.added) {
			const bool poison = added.element == Poison;
			if (added.chance[difficulty] <= 0 || (!poison && added.damage[difficulty].high <= 0))
				continue;
			Extra extra;
			extra.element = added.element;
			extra.grows = true;
			// The game turns what the table gives for poison into a rate by a rule
			// of its own, so only that the attack poisons is said.
			if (!poison)
				extra.damage = Scaled(row, added.damage[difficulty], damageByLevel[difficulty], level);
			// An element added to anything but an attack is added to a missile the
			// monster fires of itself, which carries nothing else.
			extra.kind = Extra::Spell;
			for (int attack = 0; attack < AttackCount; attack++) {
				if (added.mode == AttackModes[attack]) {
					extra.kind = Extra::OnHit;
					extra.attack = attack;
					extra.chance = (std::min)(added.chance[difficulty], 100);
				}
			}
			if (extra.kind == Extra::Spell && poison)
				continue;
			Add(extras, extra);
		}

		Blow blow;
		for (int attack = 0; attack < AttackCount; attack++)
			if (Missile(row.missiles[attack], difficulty, blow))
				AddBlow(extras, blow, Extra::OnHit, attack);
		for (const std::string& missile : row.spellMissiles)
			if (Missile(missile, difficulty, blow))
				AddBlow(extras, blow, Extra::Spell, 0);
		for (const Row::Skill& skill : row.skills)
			if (spells && spells->OfSkill(skill.name, skill.level + spells->Bonus(difficulty),
					row.place, blow))
				AddBlow(extras, blow, Extra::Spell, 0);
		return extras;
	}

	// What the missile an attack is made with does of itself in life.
	Range Thrown(const Row& row, int difficulty, int attack) const {
		Blow blow;
		return Missile(row.missiles[attack], difficulty, blow) ? blow.physical : Range();
	}

	// A monster as it is in an area of a level, or anywhere where that is zero.
	Sighting See(const Draft& draft, int difficulty, int areaLevel) const {
		const Row& row = rows[draft.row];
		// Above Normal a monster is as strong as where it is found, but for a
		// boss, which is as strong as itself everywhere.
		const bool own = difficulty == Normal || row.boss || areaLevel <= 0;
		Sighting seen;
		seen.area = -1;
		seen.level = own ? row.level[difficulty] : areaLevel;
		seen.life = Scaled(row, row.life[difficulty], lifeByLevel[difficulty], seen.level);
		for (int attack = 0; attack < AttackCount; attack++)
			seen.damage[attack] = Scaled(row, row.damage[difficulty][attack],
				damageByLevel[difficulty], seen.level);
		seen.experience = Scaled(row, Range(row.experience[difficulty], row.experience[difficulty]),
			experienceByLevel[difficulty], seen.level).low;
		// A missile carries the share of the attack its own row gives it.
		for (int attack = 0; attack < AttackCount; attack++) {
			Blow blow;
			if (Missile(row.missiles[attack], difficulty, blow)) {
				seen.damage[attack].low = seen.damage[attack].low * blow.share / WholeShare;
				seen.damage[attack].high = seen.damage[attack].high * blow.share / WholeShare;
			}
		}
		seen.extras = Extras(row, difficulty, seen.level);
		if (draft.unique) {
			seen.level += UniqueLevels;
			if (!row.boss) {
				seen.life.low *= UniqueLife[difficulty];
				seen.life.high *= UniqueLife[difficulty];
				seen.experience *= UniqueExperience;
			}
		}
		return seen;
	}
};

// What two rows have to share to be one monster of the book.
bool SameMonster(const Row& a, const Row& b) {
	if (Lower(a.name) != Lower(b.name) || a.fixedLife != b.fixedLife || a.boss != b.boss ||
			a.arms != b.arms || a.look.token != b.look.token || a.look.paletteShift != b.look.paletteShift)
		return false;
	for (int d = 0; d < DifficultyCount; d++) {
		if (a.level[d] != b.level[d] || a.life[d] != b.life[d] || a.experience[d] != b.experience[d])
			return false;
		for (int attack = 0; attack < AttackCount; attack++)
			if (a.damage[d][attack] != b.damage[d][attack])
				return false;
		for (int e = 0; e < ElementCount; e++)
			if (a.resists[d][e] != b.resists[d][e])
				return false;
	}
	return true;
}

std::string TypeWords(const Row& row) {
	std::string words;
	if (row.undead)
		words += " undead";
	if (row.demon)
		words += " demon";
	return words;
}

Draft Drafted(const Row& row, size_t at, Kind kind) {
	Draft draft;
	draft.row = at;
	draft.unique = false;
	draft.variantRow = -1;
	for (int& modifier : draft.modifiers)
		modifier = 0;
	draft.monster.name = row.name;
	draft.monster.kind = kind;
	draft.monster.rows.push_back(row.number);
	draft.monster.undead = row.undead;
	draft.monster.demon = row.demon;
	for (int attack = 0; attack < AttackCount; attack++)
		draft.monster.ranged[attack] = !row.missiles[attack].empty();
	draft.monster.look = row.look;
	return draft;
}

}	// namespace

Range LifeWith(const Range& alone, int players) {
	return WithPlayers(alone, players, LifePerPlayer);
}

Range DamageWith(const Range& alone, Difficulty difficulty, int players) {
	return difficulty == Normal ? alone : WithPlayers(alone, players, DamagePerPlayer);
}

Range ExperienceWith(const Range& alone, int players) {
	return WithPlayers(alone, players, ExperiencePerPlayer);
}

const Sighting* Monster::In(Difficulty difficulty, int area) const {
	for (const Sighting& seen : forms[difficulty].found)
		if (seen.area == area)
			return &seen;
	return NULL;
}

Book Build(const Tables& tables, const std::function<std::string(const std::string&)>& name) {
	const Spells spells(tables.skills, tables.missiles, tables.difficultyLevels);
	Reader reader;
	reader.spells = &spells;
	reader.ReadLevels(tables.monLvl);
	reader.ReadMonsters(tables.monStats, tables.monStats2, name);
	reader.ReadZones(tables.levels, name);

	std::vector<Draft> drafts;
	// The rows that are a boss, and so are not a base monster as well.
	std::set<size_t> claimed;

	for (const BossPlace& boss : BossPlaces) {
		size_t row;
		if (!reader.Fightable(boss.place.who, row))
			continue;
		Draft draft = Drafted(reader.rows[row], row, Boss);
		if (boss.name)
			draft.monster.name = boss.name;
		draft.monster.search = Lower(draft.monster.name) + " boss" + TypeWords(reader.rows[row]);
		if (boss.search)
			draft.monster.search += std::string(" ") + boss.search;
		reader.Place(boss.place, row, (int)drafts.size());
		claimed.insert(row);
		drafts.push_back(draft);
	}

	TextTable uniques(tables.superUniques);
	for (size_t at = 0; at < uniques.Rows(); at++) {
		unsigned int number = 0;
		size_t row;
		if (!uniques.Number(at, "hcidx", number) || !reader.Fightable(uniques.Cell(at, "class"), row))
			continue;
		const std::string key = Lower(Trimmed(uniques.Cell(at, "superunique")));
		const Placement* place = NULL;
		for (const Placement& candidate : SuperUniquePlaces)
			if (key.compare(candidate.who) == 0)
				place = &candidate;
		if (!place)
			continue;

		const Row& from = reader.rows[row];
		std::string shown = name(uniques.Cell(at, "name"));
		if (shown.empty())
			shown = uniques.Cell(at, "name");
		// One that is called what its own monster is called is that monster:
		// there is no other of it to be a variant of.
		const bool whole = Lower(shown) == Lower(from.name);
		Draft draft = Drafted(from, row, whole ? Boss : SuperUnique);
		draft.monster.name = shown;
		draft.monster.superUnique = (int)number;
		draft.unique = true;
		draft.variantRow = whole ? -1 : (int)row;
		for (int slot = 0; slot < ModifierSlots; slot++) {
			draft.modifiers[slot] = uniques.Int(at, "mod" + std::to_string(slot + 1));
			const Modifier* modifier = FindModifier(draft.modifiers[slot]);
			if (modifier)
				draft.monster.modifiers.push_back(modifier->name);
		}
		draft.monster.search = Lower(shown) + (whole ? " boss" : " super unique") + TypeWords(from);
		if (!reader.Place(*place, row, (int)drafts.size()))
			continue;
		if (whole)
			claimed.insert(row);
		drafts.push_back(draft);
	}

	reader.Spread();

	// Every row an area holds that is not a boss is a base monster, the rows
	// that are the same monster as one.
	std::map<size_t, size_t> baseOfRow;
	for (const Zone& zone : reader.zones) {
		for (int d = 0; d < DifficultyCount; d++) {
			for (size_t row : zone.rows[d]) {
				if (claimed.count(row) || baseOfRow.count(row))
					continue;
				size_t at = drafts.size();
				for (size_t i = 0; i < drafts.size() && at == drafts.size(); i++) {
					if (drafts[i].monster.kind == Base &&
							SameMonster(reader.rows[drafts[i].row], reader.rows[row]))
						at = i;
				}
				if (at == drafts.size()) {
					Draft draft = Drafted(reader.rows[row], row, Base);
					draft.monster.search = Lower(draft.monster.name) + TypeWords(reader.rows[row]);
					drafts.push_back(draft);
				} else {
					drafts[at].monster.rows.push_back(reader.rows[row].number);
				}
				baseOfRow.emplace(row, at);
			}
		}
	}

	// By kind and name, and the weaker first where a name is shared.
	std::vector<size_t> order(drafts.size());
	for (size_t i = 0; i < order.size(); i++)
		order[i] = i;
	std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
		const Draft& left = drafts[a];
		const Draft& right = drafts[b];
		if (left.monster.kind != right.monster.kind)
			return left.monster.kind < right.monster.kind;
		const std::string leftName = Lower(left.monster.name), rightName = Lower(right.monster.name);
		if (leftName != rightName)
			return leftName < rightName;
		return reader.rows[left.row].level[Normal] < reader.rows[right.row].level[Normal];
	});
	std::vector<int> placeOf(drafts.size());
	for (size_t i = 0; i < order.size(); i++)
		placeOf[order[i]] = (int)i;

	// The monster a row is, by its place in the book.
	std::map<size_t, int> monsterOfRow;
	for (size_t i = 0; i < drafts.size(); i++)
		if (drafts[i].monster.kind == Boss)
			monsterOfRow.emplace(drafts[i].row, placeOf[i]);
	for (const std::pair<const size_t, size_t>& base : baseOfRow)
		monsterOfRow.emplace(base.first, placeOf[base.second]);

	Book book;
	std::vector<const Draft*> draftOf;
	for (size_t at : order) {
		Draft& draft = drafts[at];
		Monster& monster = draft.monster;
		std::sort(monster.rows.begin(), monster.rows.end());
		if (draft.variantRow >= 0) {
			std::map<size_t, int>::const_iterator base = monsterOfRow.find((size_t)draft.variantRow);
			if (base != monsterOfRow.end())
				monster.variantOf = base->second;
		}
		const Row& row = reader.rows[draft.row];
		for (int d = 0; d < DifficultyCount; d++) {
			for (int e = 0; e < ElementCount; e++) {
				monster.forms[d].resists[e] = row.resists[d][e];
				for (int id : draft.modifiers) {
					const Modifier* modifier = FindModifier(id);
					if (modifier)
						monster.forms[d].resists[e] += modifier->resists[e];
				}
			}
		}
		book.monsters.push_back(monster);
		draftOf.push_back(&draft);
	}

	// The rows of levels.txt that are one area to a player are one area here:
	// the same name in the same act, as strong and holding the same monsters.
	std::vector<std::set<int>> held[DifficultyCount];
	for (const Zone& zone : reader.zones) {
		std::set<int> monsters[DifficultyCount];
		for (int d = 0; d < DifficultyCount; d++) {
			for (size_t row : zone.rows[d]) {
				std::map<size_t, int>::const_iterator found = monsterOfRow.find(row);
				if (found != monsterOfRow.end())
					monsters[d].insert(found->second);
			}
			for (size_t unique : zone.uniques)
				monsters[d].insert(placeOf[unique]);
		}

		size_t at = book.areas.size();
		for (size_t i = 0; i < book.areas.size() && at == book.areas.size(); i++) {
			const Area& area = book.areas[i];
			bool same = area.act == zone.act && area.name == zone.name;
			for (int d = 0; same && d < DifficultyCount; d++)
				same = area.forms[d].level == zone.level[d] && held[d][i] == monsters[d];
			if (same)
				at = i;
		}
		if (at == book.areas.size()) {
			Area area;
			area.name = zone.name;
			area.act = zone.act;
			area.search = Lower(zone.name) + " act " + std::to_string(zone.act);
			if (!zone.search.empty())
				area.search += " " + zone.search;
			for (int d = 0; d < DifficultyCount; d++) {
				area.forms[d].level = zone.level[d];
				area.forms[d].monsters.assign(monsters[d].begin(), monsters[d].end());
				held[d].push_back(monsters[d]);
			}
			book.areas.push_back(area);
		}
		book.areas[at].rows.push_back(zone.id);
	}

	// By act, each act as the game numbers its areas. The areas are merged
	// before they are ordered, so what a monster holds of them is filled in
	// only once they have their places.
	std::vector<size_t> areaOrder(book.areas.size());
	for (size_t i = 0; i < areaOrder.size(); i++)
		areaOrder[i] = i;
	std::stable_sort(areaOrder.begin(), areaOrder.end(), [&](size_t a, size_t b) {
		if (book.areas[a].act != book.areas[b].act)
			return book.areas[a].act < book.areas[b].act;
		return book.areas[a].rows[0] < book.areas[b].rows[0];
	});
	std::vector<Area> ordered;
	for (size_t at : areaOrder)
		ordered.push_back(book.areas[at]);
	book.areas.swap(ordered);

	for (size_t at = 0; at < book.areas.size(); at++) {
		Area& area = book.areas[at];
		for (int d = 0; d < DifficultyCount; d++) {
			Population& population = area.forms[d];
			for (int index : population.monsters) {
				Monster& monster = book.monsters[index];
				Sighting seen = reader.See(*draftOf[index], d, population.level);
				seen.area = (int)at;
				monster.forms[d].found.push_back(seen);
				for (int e = 0; monster.kind == Base && e < ElementCount; e++)
					if (monster.forms[d].ImmuneTo((Element)e))
						population.immune[e]++;
			}
		}
	}

	for (size_t at = 0; at < book.monsters.size(); at++) {
		for (int d = 0; d < DifficultyCount; d++) {
			Form& form = book.monsters[at].forms[d];
			for (int attack = 0; attack < AttackCount; attack++)
				form.thrown[attack] = reader.Thrown(reader.rows[draftOf[at]->row], d, attack);
			// Each sighting has the same extras in the same order, differing only
			// in how much each does.
			const Sighting first = form.found.empty() ? reader.See(*draftOf[at], d, 0) : form.found[0];
			form.level = Range(first.level, first.level);
			form.life = first.life;
			form.experience = Range(first.experience, first.experience);
			form.extras = first.extras;
			for (int attack = 0; attack < AttackCount; attack++)
				form.damage[attack] = first.damage[attack];
			for (const Sighting& seen : form.found) {
				form.level.Include(Range(seen.level, seen.level));
				form.life.Include(seen.life);
				form.experience.Include(Range(seen.experience, seen.experience));
				for (int attack = 0; attack < AttackCount; attack++)
					form.damage[attack].Include(seen.damage[attack]);
				for (size_t extra = 0; extra < form.extras.size() && extra < seen.extras.size(); extra++)
					form.extras[extra].damage.Include(seen.extras[extra].damage);
			}
		}
	}
	return book;
}

namespace {
	// Handed over by the thread that reads the archives, and taken by the one
	// that draws.
	std::mutex heldLock;
	Tables held;
}

void SetTables(const Tables& tables) {
	std::lock_guard<std::mutex> hold(heldLock);
	held = tables;
}

const Book& All() {
	static Book book;
	static bool built = false;
	if (!built && StatDescriptions::IsInitialized()) {
		std::lock_guard<std::mutex> hold(heldLock);
		if (!held.monStats.empty()) {
			book = Build(held, StatDescriptions::GetString);
			built = true;
			held = Tables();
		}
	}
	return book;
}

}
