#include "doctest.h"
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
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

TEST_CASE("A line that carries on and writes on both sides of the name goes around it") {
	Imported imported = Import("ItemDisplay[ETH]: [%NAME%]%CONTINUE%");
	REQUIRE(imported.kind == Imported::IsNamePart);
	CHECK(imported.part.change == Around);
	CHECK(imported.part.text == "[%NAME%]");
	CHECK(ApplyNamePart(imported.part, "%GOLD%%NAME%") == "[%GOLD%%NAME%]");

	// A colour ahead of the name is only the name's colour with nothing after it.
	imported = Import("ItemDisplay[UNI]: %GOLD%%NAME% %RED%!%CONTINUE%");
	CHECK(imported.part.change == Around);
	CHECK(imported.part.text == "%GOLD%%NAME% %RED%!");

	// The older filter writes the name everywhere a line says it.
	imported = Import("ItemDisplay[UNI]: %NAME%%NAME%%CONTINUE%");
	CHECK(imported.part.change == Around);
	CHECK(ApplyNamePart(imported.part, "N") == "NN");
}

TEST_CASE("What the Forge has no way of saying is refused, with why") {
	CHECK(Refused("UNI rin") == "Not an ItemDisplay line: it has to start with ItemDisplay[");
	CHECK(Refused("ItemDisplay[UNI rin") ==
		"Not an ItemDisplay line: its condition has to end with ]:");
	CHECK(Refused("ItemDisplay[rvs]: %PURPLE%R1%MAP-91%%CONTINUE%").find("cannot mark the map") !=
		std::string::npos);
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

	// The few lines that carry on while marking the map are the only ones turned
	// away.
	CHECK(rules > 3000);
	CHECK(parts > 40);
	CHECK(refused < 10);
	// The tiers were seeded from this file, so much of it falls into them.
	CHECK(tiered > 500);

	Compiled compiled(gathered, settings);
	CHECK(compiled.Problems().empty());
}

TEST_CASE("A line that only describes an item adds to its description and leaves its name") {
	Imported imported = Import("ItemDisplay[NMAG !RW CHEST SOCK=3]: {%WHITE%Enigma: %ORANGE%JahIthBer}");
	REQUIRE(imported.kind == Imported::IsNamePart);
	CHECK(imported.part.condition == "NMAG !RW CHEST SOCK=3");
	CHECK(imported.part.change == Prefix);
	CHECK(imported.part.text.empty());
	CHECK(imported.part.description == "%WHITE%Enigma: %ORANGE%JahIthBer");
	CHECK(ApplyNamePart(imported.part, "%NAME%") == "%NAME%");

	// So does one that carries on without naming anything.
	imported = Import("ItemDisplay[UNI]: {%GOLD%Unique}%CONTINUE%");
	REQUIRE(imported.kind == Imported::IsNamePart);
	CHECK(ApplyNamePart(imported.part, "%NAME%") == "%NAME%");
	CHECK(imported.part.description == "%GOLD%Unique");

	// One that marks the map as well is still a rule.
	CHECK(Import("ItemDisplay[rin]: {A ring}%DOT-84%").kind == Imported::IsRule);
}

namespace {

ItemFilterSettings Settings() {
	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	return settings;
}

std::vector<ImportEntry> Read(const std::string& text, const Filter& filter = Filter(),
		const std::map<std::string, std::string>& aliases = NoAliases) {
	return ReadImport(text, filter, aliases, Settings());
}

}  // namespace

TEST_CASE("Every ItemDisplay line of a text is read, in order, and nothing else") {
	std::vector<ImportEntry> entries = Read(
		"Item Filter: BH.cfg\r\n"
		"ItemDisplay[rin]: %NAME%\r\n"
		"\r\n"
		"  ItemDisplay[amu]: %GOLD%%NAME%%CONTINUE%  \r\n"
		"ItemDisplay [jew]: %NAME%\n"
		"ItemDisplay[UNI rin]:\n");
	REQUIRE(entries.size() == 3);
	CHECK(entries[0].line == 2);
	CHECK(entries[0].imported.kind == Imported::IsRule);
	CHECK(entries[0].imported.rule.condition == "rin");
	CHECK(entries[1].line == 4);
	CHECK(entries[1].text == "ItemDisplay[amu]: %GOLD%%NAME%%CONTINUE%");
	CHECK(entries[1].imported.kind == Imported::IsNamePart);
	CHECK(entries[2].line == 6);
	CHECK(entries[2].imported.rule.hide);
	for (const ImportEntry& entry : entries) {
		CHECK(entry.status == ImportEntry::Ready);
		CHECK(entry.take);
	}
	CHECK_FALSE(entries[0].imported.rule.enabled);
	CHECK_FALSE(entries[1].imported.part.enabled);
}

TEST_CASE("A line is named by its own comment, or else by the comment over its lines") {
	std::vector<ImportEntry> entries = Read(
		"// Flawless Amethyst - also notify\n"
		"ItemDisplay[GEM=4 (GEMTYPE=1) FILTLVL<2]: %NAME%%dot-66%\n"
		"ItemDisplay[GEM=4 (GEMTYPE=1) FILTLVL>1]: %NAME%%dot-66% // quietly\n"
		"// ====\n"
		"ItemDisplay[GEM=4 (GEMTYPE=6)]: %NAME%\n"
		"\n"
		"ItemDisplay[GEM=4 (GEMTYPE=5)]: %NAME%\n"
		"ItemDisplay[7wa]: %NAME%%CONTINUE% // Yari\n");
	REQUIRE(entries.size() == 5);
	CHECK(entries[0].imported.rule.name == "Flawless Amethyst - also notify");
	CHECK(entries[1].imported.rule.name == "quietly");
	// A comment with no word in it names nothing.
	CHECK(entries[2].imported.rule.name == "Flawless Amethyst - also notify");
	// A blank line ends what a comment heads.
	CHECK(entries[3].imported.rule.name.empty());
	CHECK(entries[4].imported.part.name == "Yari");
}

TEST_CASE("The text's own aliases are written out, ahead of those given") {
	std::map<std::string, std::string> given;
	given["goodbase"] = "ELT";
	given["charm"] = "cm1 OR cm2 OR cm3";

	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[goodbase ETH]: %NAME%\n"
		"ConditionGroup[goodbase]: ELT OR EXC // later in the file, still read first\n"
		"ConditionGroup[goodbase]: NORM\n"
		"ItemDisplay[charm UNI]: %NAME%\n",
		Filter(), given);
	REQUIRE(entries.size() == 2);
	CHECK(entries[0].imported.rule.condition == "(ELT OR EXC) ETH");
	CHECK(entries[1].imported.rule.condition == "(cm1 OR cm2 OR cm3) UNI");
}

TEST_CASE("A region heads the lines up to its end") {
	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %NAME%\n"
		"// #region - Runes\n"
		"ItemDisplay[r33]: %NAME%\n"
		"//#region High runes\n"
		"ItemDisplay[r30]: %NAME%\n"
		"// #endregion - High runes\n"
		"ItemDisplay[r20]: %NAME%\n"
		"// #endregion - Runes\n"
		"ItemDisplay[amu]: %NAME%\n");
	REQUIRE(entries.size() == 5);
	CHECK(entries[0].heading.empty());
	CHECK(entries[1].heading == "Runes");
	CHECK(entries[2].heading == "High runes");
	CHECK(entries[3].heading == "Runes");
	CHECK(entries[4].heading.empty());
	// A region's own line names no rule.
	CHECK(entries[1].imported.rule.name.empty());
}

TEST_CASE("A line commented out is read, and is not taken to begin with") {
	std::vector<ImportEntry> entries = Read(
		"// Sapphires for upping ists\n"
		"//ItemDisplay[gsb]: %NAME%%dot-97% // flawed\n"
		"ItemDisplay[gsb]: %NAME%%dot-97%\n");
	REQUIRE(entries.size() == 2);
	CHECK(entries[0].commentedOut);
	CHECK(entries[0].status == ImportEntry::Ready);
	CHECK_FALSE(entries[0].take);
	CHECK(entries[0].imported.rule.condition == "gsb");
	CHECK(entries[0].imported.rule.name == "flawed");
	// The older filter never read it, so the same line after it is no repeat.
	CHECK(entries[1].status == ImportEntry::Ready);
	CHECK(entries[1].take);
	CHECK(entries[1].imported.rule.name == "Sapphires for upping ists");
}

TEST_CASE("A line the Forge or an earlier line already has is not taken") {
	Filter filter;
	filter.groups.push_back(Group());
	Imported held = Import("ItemDisplay[rin]: %GOLD%%NAME%%DOT-84%");
	held.rule.name = "Rings";
	held.rule.enabled = true;
	filter.groups[0].rules.push_back(held.rule);
	filter.nameParts.push_back(Import("ItemDisplay[ETH]: %GRAY%%NAME%%CONTINUE%").part);

	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %GOLD%%NAME%%DOT-84% // named otherwise\n"
		"ItemDisplay[ETH]: %GRAY%%NAME%%CONTINUE%\n"
		"ItemDisplay[amu]: %NAME%\n"
		"ItemDisplay[amu]: %NAME%\n"
		"ItemDisplay[amu]: %GOLD%%NAME%\n", filter);
	REQUIRE(entries.size() == 5);
	CHECK(entries[0].status == ImportEntry::AlreadyIn);
	CHECK(entries[0].reason == "Already in the Forge");
	CHECK_FALSE(entries[0].take);
	CHECK(entries[1].status == ImportEntry::AlreadyIn);
	CHECK(entries[2].status == ImportEntry::Ready);
	CHECK(entries[3].status == ImportEntry::AlreadyIn);
	CHECK(entries[3].reason == "The same as line 3");
	CHECK(entries[4].status == ImportEntry::Ready);
}

TEST_CASE("A line that cannot be brought across says why") {
	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[UNI rin: %NAME%\n"
		"ItemDisplay[(UNI]: %NAME%\n"
		"ItemDisplay[ETH OR]: %GRAY%%NAME%%CONTINUE%\n"
		"ItemDisplay[rin]: %NAME%\n");
	REQUIRE(entries.size() == 4);
	CHECK(entries[0].status == ImportEntry::Refused);
	CHECK(entries[0].reason == "Not an ItemDisplay line: its condition has to end with ]:");
	CHECK(entries[1].status == ImportEntry::Refused);
	CHECK(entries[1].reason == "Its condition cannot be read. A bracket is opened and never closed");
	CHECK(entries[2].status == ImportEntry::Refused);
	CHECK(entries[2].reason == "Its condition cannot be read. Nothing follows OR");
	CHECK_FALSE(entries[2].take);
	CHECK(entries[3].status == ImportEntry::Ready);
}

TEST_CASE("Lines with no heading go to the end of the group asked for") {
	Filter filter;
	filter.groups.resize(2);
	filter.groups[0].rules.push_back(Import("ItemDisplay[amu]: %NAME%").rule);

	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %NAME%\n"
		"ItemDisplay[ETH]: %GRAY%%NAME%%CONTINUE%\n"
		"//ItemDisplay[jew]: %NAME%\n"
		"ItemDisplay[UNI]:\n");
	entries[2].take = true;
	ImportAdded added = AddImport(filter, entries, 0, "Imported", true);
	CHECK(added.rules == 3);
	CHECK(added.nameParts == 1);
	CHECK(added.newGroups == 0);
	CHECK(added.firstGroup == 0);
	REQUIRE(filter.groups.size() == 2);
	REQUIRE(filter.groups[0].rules.size() == 4);
	CHECK(filter.groups[0].rules[1].condition == "rin");
	CHECK(filter.groups[0].rules[1].enabled);
	CHECK(filter.groups[0].rules[2].condition == "jew");
	CHECK_FALSE(filter.groups[0].rules[2].enabled);
	CHECK(filter.groups[0].rules[3].hide);
	REQUIRE(filter.nameParts.size() == 1);
	CHECK(filter.nameParts[0].enabled);
}

TEST_CASE("Headed lines go into new groups, one for each run, in order") {
	Filter filter;
	filter.groups.resize(1);

	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %NAME%\n"
		"// #region - Runes\n"
		"ItemDisplay[r33]: %NAME%\n"
		"ItemDisplay[r30]: %NAME%\n"
		"// #endregion\n"
		"ItemDisplay[amu]: %NAME%\n"
		"// #region - Runes\n"
		"ItemDisplay[r20]: %NAME%\n"
		"// #endregion\n");
	ImportAdded added = AddImport(filter, entries, 0, "BH", false);
	CHECK(added.rules == 5);
	CHECK(added.newGroups == 4);
	CHECK(added.firstGroup == 1);
	REQUIRE(filter.groups.size() == 5);
	CHECK(filter.groups[0].rules.empty());
	CHECK(filter.groups[1].name == "BH");
	CHECK(filter.groups[2].name == "Runes");
	CHECK(filter.groups[2].rules.size() == 2);
	CHECK(filter.groups[3].name == "BH");
	CHECK(filter.groups[4].name == "Runes");
	for (size_t g = 1; g < filter.groups.size(); g++) {
		CHECK(filter.groups[g].enabled);
		for (const ItemForge::Rule& rule : filter.groups[g].rules)
			CHECK_FALSE(rule.enabled);
	}
}

TEST_CASE("A whole filter file comes across in groups the Forge can read") {
	std::ifstream file("Packaging/BH.cfg", std::ios::binary);
	REQUIRE(file.is_open());
	std::stringstream text;
	text << file.rdbuf();

	Filter filter = Defaults();
	std::vector<ImportEntry> entries = ReadImport(text.str(), filter, NoAliases, Settings());
	unsigned int live = 0, commented = 0, refused = 0, already = 0, taken = 0;
	for (const ImportEntry& entry : entries) {
		(entry.commentedOut ? commented : live)++;
		refused += entry.status == ImportEntry::Refused;
		already += entry.status == ImportEntry::AlreadyIn;
		taken += entry.take;
	}
	CHECK(live == 3287);
	CHECK(commented > 700);
	CHECK(refused < 10);
	// The name parts the Forge starts with were seeded from this file.
	CHECK(already > 20);
	CHECK(taken > 3000);

	// Every line is under a region; Info has none the filter reads, and the
	// Item Descriptions are all name parts.
	ImportAdded added = AddImport(filter, entries, -1, "BH.cfg", true);
	CHECK(added.newGroups == 14);
	REQUIRE(filter.groups.size() == 14);
	CHECK(filter.groups[0].name == "Gems");

	Compiled compiled(filter, Settings());
	CHECK(compiled.Problems().empty());
}

TEST_CASE("What an import would do is said in a sentence") {
	Filter filter;
	filter.groups.resize(1);
	filter.groups[0].rules.push_back(Import("ItemDisplay[amu]: %NAME%").rule);

	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %NAME%\n"
		"ItemDisplay[jew]: %NAME%\n"
		"ItemDisplay[ETH]: %GRAY%%NAME%%CONTINUE%\n"
		"ItemDisplay[amu]: %NAME%\n"
		"ItemDisplay[(UNI]: %NAME%\n"
		"//ItemDisplay[cm1]: %NAME%\n", filter);
	Filter into = filter;
	CHECK(DescribeImport(entries, AddImport(into, entries, 0, "Imported", true)) ==
		"Adds 2 rules and 1 name part. Leaves out 1 already in the Forge, "
		"1 with errors and 1 commented out.");

	entries[1].take = false;
	into = filter;
	CHECK(DescribeImport(entries, AddImport(into, entries, -1, "Imported", true)) ==
		"Adds 1 rule in a new group and 1 name part. Leaves out 1 already in the Forge, "
		"1 with errors, 1 commented out and 1 unticked.");

	for (ImportEntry& entry : entries)
		entry.take = false;
	into = filter;
	CHECK(DescribeImport(entries, AddImport(into, entries, 0, "Imported", true)).find("Adds nothing.") == 0);
	CHECK(DescribeImport(std::vector<ImportEntry>(), ImportAdded()) == "Adds nothing.");

	ImportAdded many;
	many.rules = 3100;
	many.newGroups = 14;
	CHECK(DescribeImport(std::vector<ImportEntry>(), many) == "Adds 3,100 rules in 14 new groups.");
}

TEST_CASE("The lines listed are narrowed by what became of them") {
	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %NAME%\n"
		"ItemDisplay[rin]: %NAME%\n"
		"ItemDisplay[(UNI]: %NAME%\n"
		"//ItemDisplay[jew]: %NAME%\n"
		"//ItemDisplay[(SET]: %NAME%\n");
	REQUIRE(entries.size() == 5);

	auto listed = [&](ImportShow show, bool commented) {
		std::vector<unsigned int> lines;
		for (const ImportEntry& entry : entries)
			if (IsListed(entry, show, commented))
				lines.push_back(entry.line);
		return lines;
	};
	typedef std::vector<unsigned int> Lines;
	CHECK(listed(ShowAll, false) == Lines({ 1, 2, 3 }));
	CHECK(listed(ShowAll, true) == Lines({ 1, 2, 3, 4, 5 }));
	CHECK(listed(ShowNew, true) == Lines({ 1, 4 }));
	CHECK(listed(ShowAlreadyIn, true) == Lines({ 2 }));
	CHECK(listed(ShowErrors, false) == Lines({ 3 }));
	CHECK(listed(ShowErrors, true) == Lines({ 3, 5 }));

	CHECK(ImportShowLabels(entries, false) ==
		std::vector<std::string>({ "All 3", "New 1", "Already in 1", "Errors 1" }));
	CHECK(ImportShowLabels(std::vector<ImportEntry>(1200, entries[0]), false)[ShowAll] == "All 1,200");
}

TEST_CASE("An import is named by what it adds") {
	ImportAdded added;
	CHECK(ImportTitle(added) == "Import");
	added.rules = 1;
	CHECK(ImportTitle(added) == "Import 1 rule");
	added.rules = 3225;
	added.nameParts = 1;
	CHECK(ImportTitle(added) == "Import 3,225 rules and 1 name part");
	added.rules = 0;
	added.nameParts = 2;
	CHECK(ImportTitle(added) == "Import 2 name parts");
}

TEST_CASE("Each line says what it becomes") {
	std::vector<ImportEntry> entries = Read(
		"ItemDisplay[rin]: %NAME%\n"
		"ItemDisplay[jew]:\n"
		"ItemDisplay[ETH]: %GRAY%%NAME%%CONTINUE%\n"
		"//ItemDisplay[cm1]: %NAME%\n", Defaults());
	REQUIRE(entries.size() == 4);
	CHECK(ImportBecomes(entries[0]) == "Rule");
	CHECK(ImportBecomes(entries[1]) == "Hiding rule");
	CHECK(ImportBecomes(entries[2]) == "Name part");
	CHECK(ImportBecomes(entries[3]) == "Rule, switched off");

	ImportEntry tiered;
	tiered.imported.rule.tier = "Runes";
	CHECK(ImportBecomes(tiered) == "Rule in Runes");
}
