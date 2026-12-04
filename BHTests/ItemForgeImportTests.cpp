#include "doctest.h"
#include <fstream>
#include <map>
#include <string>
#include "Drawing/MapIcon/MapIcon.h"
#include "ItemFilter.h"
#include "ItemForgeImport.h"

/*
 * A line of BH.cfg read as a rule or a name part of the Forge's.
 */

using namespace ItemForge;

namespace {

const std::map<std::string, std::string> NoAliases;

Imported Import(const std::string& line, const Filter& filter = Defaults()) {
	Imported imported;
	std::string error;
	bool read = ImportLine(line, filter, NoAliases, imported, &error);
	INFO("line: " << line << " error: " << error);
	REQUIRE(read);
	return imported;
}

std::string Refused(const std::string& line) {
	Imported imported;
	std::string error;
	CHECK_FALSE(ImportLine(line, Defaults(), NoAliases, imported, &error));
	return error;
}

}  // namespace

TEST_CASE("A line that styles as a tier does is put in that tier") {
	Imported imported = Import(
		"ItemDisplay[RUNE>28 RUNE<32]: %PURPLE%<<< %ORANGE%T1%MAP%%LINE-68% %NAME%%notify-8%%PURPLE% >>>");
	REQUIRE(imported.kind == Imported::IsRule);
	const ItemForge::Rule& rule = imported.rule;
	CHECK(rule.condition == "RUNE>28 RUNE<32");
	CHECK_FALSE(rule.hide);
	CHECK_FALSE(rule.enabled);
	CHECK(rule.tier == "T1");
	// The label is the line's own, around the name as the line had it.
	CHECK(rule.sets == Label);
	CHECK(rule.look.label == "%PURPLE%<<< %ORANGE%T1 %NAME%%PURPLE% >>>");

	imported = Import("ItemDisplay[tes]: %RED%T3%MAP% %NAME%%notify-1%%TIER-3%{%WHITE%Cube four} // essence");
	CHECK(imported.rule.tier == "T3");
	CHECK(imported.rule.sets == 0);
	CHECK(imported.rule.description == "%WHITE%Cube four");
}

TEST_CASE("A tier's sound does not keep a line out of it") {
	Filter filter = Defaults();
	filter.tiers[2].look.sound = 242;

	Imported imported = Import("ItemDisplay[tes]: %RED%T3%MAP% %NAME%%notify-1%%TIER-3%", filter);
	CHECK(imported.rule.tier == "T3");
	// Nothing of its own, so the sound it makes is the tier's.
	CHECK(imported.rule.sets == 0);
	CHECK(Resolve(filter, imported.rule).sound == 242);
}

TEST_CASE("A line no tier styles as sets its whole look") {
	Imported imported = Import(
		"ItemDisplay[UNI rin]: %GOLD%Ring %NAME%%BORDER-0A%%MAP-60%%LINE-9B%%NOTIFY-DEAD%%TIER-2%%NOTRACK%");
	const ItemForge::Rule& rule = imported.rule;
	CHECK(rule.tier.empty());
	CHECK(rule.sets == AllParts);
	CHECK(rule.look.label == "%GOLD%Ring %NAME%");
	// The 8 pixel box, filled in the map colour inside the border's.
	CHECK(rule.look.marker.icon == MapIcon::Square);
	CHECK(rule.look.marker.size == 4);
	CHECK(rule.look.marker.fillColor == 0x60);
	CHECK(rule.look.marker.borderColor == 0x0A);
	CHECK(rule.look.marker.line);
	CHECK(rule.look.marker.lineColor == 0x9B);
	CHECK(rule.look.notify == NotifyOff);
	CHECK(rule.look.pingLevel == 2);
	CHECK(rule.look.noTracking);

	imported = Import("ItemDisplay[key]: %NAME%%DOT-84%");
	CHECK(imported.rule.look.marker.size == 2);
	CHECK(imported.rule.look.marker.fillColor == 0x84);
	CHECK(imported.rule.look.marker.borderColor == MapIcon::NoColor);
	CHECK_FALSE(imported.rule.look.marker.line);
}

TEST_CASE("A line that only names an item is a rule with no marker") {
	Imported imported = Import("ItemDisplay[hp1 CLVL<15]: %NAME%");
	CHECK_FALSE(imported.rule.hide);
	CHECK(imported.rule.look.label == "%NAME%");
	CHECK(imported.rule.look.marker.icon == MapIcon::None);
	CHECK(imported.rule.tier.empty());
}

TEST_CASE("A line that says nothing of an item hides it") {
	Imported imported = Import("ItemDisplay[MAG !ID (NORM OR EXC)]:");
	CHECK(imported.kind == Imported::IsRule);
	CHECK(imported.rule.hide);
	CHECK(imported.rule.condition == "MAG !ID (NORM OR EXC)");

	// Nothing but colours and spaces is still nothing.
	CHECK(Import("ItemDisplay[isc]: %WHITE% ").rule.hide);
}

TEST_CASE("A line that carries on is a name part") {
	Imported imported = Import("ItemDisplay[UNI]: %GOLD%%NAME%%CONTINUE%");
	REQUIRE(imported.kind == Imported::IsNamePart);
	CHECK(imported.part.condition == "UNI");
	CHECK(imported.part.change == Colour);
	CHECK(imported.part.text == "GOLD");

	imported = Import("ItemDisplay[ETH]: %DARK_GREEN%Eth %NAME%%CONTINUE%");
	CHECK(imported.part.change == Prefix);
	CHECK(imported.part.text == "%DARK_GREEN%Eth ");

	imported = Import("ItemDisplay[SOCK>0 !RW NMAG]: %NAME% %RED%(%SOCKETS%)%CONTINUE%");
	CHECK(imported.part.change == Suffix);
	CHECK(imported.part.text == " %RED%(%SOCKETS%)");

	imported = Import("ItemDisplay[hp5]: %RED%+ %WHITE%H5%CONTINUE%");
	CHECK(imported.part.change == Replace);
	CHECK(imported.part.text == "%RED%+ %WHITE%H5");
}

TEST_CASE("What the Forge has no way of saying is refused, with why") {
	CHECK(Refused("UNI rin") == "Not an ItemDisplay line: it has to start with ItemDisplay[");
	CHECK(Refused("ItemDisplay[UNI rin") ==
		"Not an ItemDisplay line: its condition has to end with ]:");
	CHECK(Refused("ItemDisplay[rvs]: %PURPLE%R1%MAP-91%%CONTINUE%").find("cannot mark the map") !=
		std::string::npos);
	CHECK(Refused("ItemDisplay[ETH]: [%NAME%]%CONTINUE%").find("both sides") != std::string::npos);
}

TEST_CASE("Lines pasted together are refused, a comment between them or not") {
	const std::string why = "More than one ItemDisplay line: paste them one at a time";
	CHECK(Refused("ItemDisplay[rin]: %NAME% ItemDisplay[amu]: %NAME%") == why);
	CHECK(Refused("ItemDisplay[rin]: %NAME% // rings ItemDisplay[amu]: %NAME%") == why);
}

TEST_CASE("An alias the file defines is written out where the line names it") {
	std::map<std::string, std::string> aliases;
	aliases["goodbase"] = "ELT OR EXC";

	Imported imported;
	REQUIRE(ImportLine("ItemDisplay[goodbase ETH SOCK=4]: %NAME%", Defaults(), aliases, imported));
	CHECK(imported.rule.condition == "(ELT OR EXC) ETH SOCK=4");
}

TEST_CASE("Every shipped line comes across as a rule or a name part the Forge can read") {
	std::ifstream file("Packaging/BH.cfg");
	REQUIRE(file.is_open());

	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;

	Filter base = Defaults();
	Filter gathered;
	gathered.tiers = base.tiers;
	Group group;
	unsigned int rules = 0, parts = 0, tiered = 0, refused = 0;
	std::string line;
	while (std::getline(file, line)) {
		if (line.compare(0, 12, "ItemDisplay[") != 0)
			continue;
		Imported imported;
		std::string error;
		if (!ImportLine(line, base, NoAliases, imported, &error)) {
			refused++;
			continue;
		}
		if (imported.kind == Imported::IsNamePart) {
			gathered.nameParts.push_back(imported.part);
			parts++;
		} else {
			group.rules.push_back(imported.rule);
			rules++;
			if (!imported.rule.tier.empty())
				tiered++;
		}
	}
	gathered.groups.push_back(group);

	// The few lines that carry on while marking the map or writing around the
	// name are the only ones turned away.
	CHECK(rules > 3000);
	CHECK(parts > 40);
	CHECK(refused < 10);
	// The tiers were seeded from this file, so much of it falls into them.
	CHECK(tiered > 500);

	Compiled compiled(gathered, settings);
	CHECK(compiled.Problems().empty());
}
