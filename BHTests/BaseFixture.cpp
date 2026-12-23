#include "BaseFixture.h"
#include <fstream>
#include "doctest.h"
#include "CaptureFormat.h"

namespace BaseFixture {
	namespace {
		struct Alike {
			const char* code;
			const char* name;
			const char* like;
			unsigned char level;	// as Weapons.txt and Armor.txt have it
		};

		const Alike Unrecorded[] = {
			{ "obf", "Dimensional Shard", "obd", 85 },
			{ "nef", "Bloodlord Skull", "neb", 85 },
			{ "7wa", "Berserker Axe", "7la", 85 },
			{ "7gi", "Glorious Axe", "7la", 85 },
			{ "7gd", "Colossus Blade", "7fb", 85 },
			{ "7gm", "Thunder Maul", "7m7", 85 },
			{ "7p7", "War Pike", "7st", 85 },
			{ "urn", "Corona", "uhm", 85 },
			{ "uth", "Lacquered Plate", "uar", 82 },
			{ "7fl", "Scourge", "7mt", 76 },
			{ "ush", "Troll Nest", "uit", 76 },
			{ "6lw", "Hydra Bow", "6s7", 85 },
			{ "6ws", "Archon Staff", "6cs", 85 },
			{ "9ws", "Divine Scepter", "wsp", 45 },
		};
	}

	std::map<std::string, ItemAttributes>& Bases() {
		static std::map<std::string, ItemAttributes> bases;
		if (!bases.empty())
			return bases;

		std::ifstream file("BHTests/fixtures/tables.txt");
		REQUIRE(file.is_open());
		std::string line;
		while (std::getline(file, line)) {
			if (!line.empty() && line[line.length() - 1] == '\r')
				line.erase(line.length() - 1);
			CaptureFormat::Fields r = CaptureFormat::ParseLine(line);
			if (r.type != "itemattrs")
				continue;
			ItemAttributes item = {};
			std::string code = r.Text("code");
			item.name = r.Text("name");
			item.category = r.Text("category");
			for (size_t c = 0; c < code.length() && c < 4; c++)
				item.code[c] = code[c];
			item.flags = (unsigned int)r.Number("flags");
			item.flags2 = (unsigned int)r.Number("flags2");
			item.qualityLevel = (unsigned char)r.Number("qualityLevel");
			item.magicLevel = (unsigned char)r.Number("magicLevel");
			bases[code] = item;
		}
		for (const Alike& each : Unrecorded) {
			if (bases.count(each.code))
				continue;
			REQUIRE_MESSAGE(bases.count(each.like), each.like);
			bases[each.code] = bases[each.like];
			bases[each.code].name = each.name;
			bases[each.code].qualityLevel = each.level;
		}
		for (int rune = 1; rune <= 33; rune++) {
			std::string code = (rune < 10 ? "r0" : "r") + std::to_string(rune);
			if (!bases.count(code)) {
				bases[code] = bases["r31"];
				bases[code].name = code;
			}
		}
		return bases;
	}

	ItemAttributes* LookUp(const std::string& code) {
		std::map<std::string, ItemAttributes>::iterator found = Bases().find(code);
		return found == Bases().end() ? NULL : &found->second;
	}
}
