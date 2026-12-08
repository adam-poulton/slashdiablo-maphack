#include "doctest.h"
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>
#include "Modules/ChatLink/LinkDescribe.h"
#include "Modules/ChatLink/LinkFuzz.h"
#include "Modules/ChatLink/LinkTables.h"
#include "StatDescriptions.h"
#include "TableFixture.h"
#include "TableReader.h"

/*
 * What a chat link reads as, described from the game's own tables stood up
 * from fixtures. The lines are asserted as the player reads them in the game's
 * own tooltip, worded by the string table text the game uses for each.
 */

using ItemLink::Link;
using ItemLink::Stat;
using Drawing::TooltipLine;

namespace {

// Text the trimmed string fixture leaves out, as the 1.13c tables word it.
const char* const kStrings =
	"strModFireDamage\t+%d fire damage\n"
	"strModFireDamageRange\tAdds %d-%d fire damage\n"
	"strModPoisonDamage\t+%d poison damage over %d seconds\n"
	"strModPoisonDamageRange\tAdds %d-%d poison damage over %d seconds\n"
	"strModMinDamage\t+%d damage\n"
	"strModMinDamageRange\tAdds %d-%d damage\n"
	"ItemStats1b\tUnidentified\n"
	"ItemStats1i\tQuantity:\n"
	"ItemStats1j\tof\n"
	"PlayerNameOnItemstring\t%s's\n";

LinkTables& Fixture() {
	static LinkTables tables;
	static bool loaded = false;
	if (!loaded) {
		TableFixture::Load();
		std::istringstream strings(kStrings);
		StatDescriptions::LoadStrings(strings);
		loaded = true;
	}
	return tables;
}

unsigned int Base(const char* code) {
	int base = Fixture().BaseIndex(code);
	REQUIRE_MESSAGE(base >= 0, "not in the fixture: " << code);
	return (unsigned int)base;
}

unsigned int StatId(const char* name) {
	int id = StatDescriptions::StatId(name);
	REQUIRE_MESSAGE(id >= 0, "not in the fixture: " << name);
	return (unsigned int)id;
}

std::vector<std::string> Texts(const std::vector<TooltipLine>& lines) {
	std::vector<std::string> texts;
	for (size_t i = 0; i < lines.size(); i++)
		texts.push_back(lines[i].text);
	return texts;
}

bool Has(const std::vector<TooltipLine>& lines, const std::string& text) {
	std::vector<std::string> texts = Texts(lines);
	return std::find(texts.begin(), texts.end(), text) != texts.end();
}

const TooltipLine* Find(const std::vector<TooltipLine>& lines, const std::string& text) {
	for (size_t i = 0; i < lines.size(); i++) {
		if (lines[i].text == text)
			return &lines[i];
	}
	return NULL;
}

// The blue lines a link's stats come to, and nothing else.
std::vector<std::string> StatLines(const std::vector<Stat>& stats) {
	Link link;
	link.base = Base("amu");
	link.quality = ITEM_QUALITY_NORMAL;
	link.identified = true;
	link.stats = stats;
	std::vector<TooltipLine> lines = LinkDescribe::Tooltip(link, Fixture());
	std::vector<std::string> blue;
	for (size_t i = 0; i < lines.size(); i++) {
		if (lines[i].color == Blue)
			blue.push_back(lines[i].text);
	}
	return blue;
}

Link Shako() {
	Link link;
	link.base = Base("uap");
	link.quality = ITEM_QUALITY_UNIQUE;
	link.level = 85;
	link.requiredLevel = 62;
	link.identified = true;
	link.row = 2;
	link.defense = 141;
	link.durability = 12;
	link.maxDurability = 12;
	link.stats.push_back(Stat(StatId("item_allskills"), 0, 2));
	link.stats.push_back(Stat(StatId("strength"), 0, 2));
	link.stats.push_back(Stat(StatId("energy"), 0, 2));
	link.stats.push_back(Stat(StatId("dexterity"), 0, 2));
	link.stats.push_back(Stat(StatId("vitality"), 0, 2));
	link.stats.push_back(Stat(StatId("item_magicbonus"), 0, 50));
	return link;
}

}	// namespace

TEST_CASE("a unique link is named and coloured as the game names it") {
	Link link = Shako();
	CHECK(LinkDescribe::Name(link, Fixture()) == "Harlequin Crest");
	CHECK(LinkDescribe::Color(link) == Gold);

	std::vector<TooltipLine> lines = LinkDescribe::Tooltip(link, Fixture());
	REQUIRE(lines.size() >= 2);
	CHECK(lines[0].text == "Harlequin Crest");
	CHECK(lines[0].color == Gold);
	CHECK(lines[1].text == "Shako");
	CHECK(Has(lines, "Defense: 141"));
	CHECK(Has(lines, "Durability: 12 of 12"));
	CHECK(Has(lines, "Required Level: 62"));
	CHECK(Has(lines, "+2 to All Skills"));
	CHECK(Has(lines, "+2 to all Attributes"));
	CHECK(Has(lines, "50% Better Chance of Getting Magic Items"));
}

TEST_CASE("an unidentified link names its base and says it is unidentified") {
	Link link = Shako();
	link.identified = false;
	link.stats.clear();
	CHECK(LinkDescribe::Name(link, Fixture()) == "Shako");
	CHECK(LinkDescribe::Color(link) == Gold);
	std::vector<TooltipLine> lines = LinkDescribe::Tooltip(link, Fixture());
	const TooltipLine* line = Find(lines, "Unidentified");
	REQUIRE(line != NULL);
	CHECK(line->color == Red);
}

TEST_CASE("a runeword link names the runeword, its base and its runes") {
	Link link;
	link.base = Base("crs");
	link.quality = ITEM_QUALITY_NORMAL;
	link.identified = true;
	link.sockets = 4;
	link.runeword = true;
	link.runewordRow = 2;
	link.damage[0][0] = 5;
	link.damage[0][1] = 15;
	link.damage[1][0] = 0;
	CHECK(LinkDescribe::Name(link, Fixture()) == "Spirit");
	CHECK(LinkDescribe::Color(link) == Gold);

	std::vector<TooltipLine> lines = LinkDescribe::Tooltip(link, Fixture());
	REQUIRE(lines.size() >= 3);
	CHECK(lines[1].text == "Crystal Sword");
	CHECK(lines[1].color == Grey);
	CHECK(lines[2].text == "'TalThulOrtAmn'");
	CHECK(Has(lines, "One-Hand Damage: 5 to 15"));
	CHECK(Has(lines, "Socketed (4)"));
}

TEST_CASE("a plain item with sockets or ethereal is grey and says so") {
	Link link;
	link.base = Base("crs");
	link.quality = ITEM_QUALITY_NORMAL;
	link.identified = true;
	link.ethereal = true;
	link.sockets = 3;
	CHECK(LinkDescribe::Name(link, Fixture()) == "Crystal Sword");
	CHECK(LinkDescribe::Color(link) == Grey);
	CHECK(Has(LinkDescribe::Tooltip(link, Fixture()),
		"Ethereal (Cannot be Repaired), Socketed (3)"));

	link.quality = ITEM_QUALITY_SUPERIOR;
	CHECK(LinkDescribe::Name(link, Fixture()) == "Superior Crystal Sword");
	link.quality = ITEM_QUALITY_INFERIOR;
	link.row = 1;
	CHECK(LinkDescribe::Name(link, Fixture()) == "Cracked Crystal Sword");
}

TEST_CASE("a magic link is named by its affix rows") {
	REQUIRE(::Tables::MagicPrefix.size() > 1);
	REQUIRE(::Tables::MagicSuffix.size() > 1);
	Link link;
	link.base = Base("amu");
	link.quality = ITEM_QUALITY_MAGIC;
	link.identified = true;
	std::string ring = LinkDescribe::Name(link, Fixture());
	CHECK(LinkDescribe::Color(link) == Blue);

	std::string prefix, suffix;
	for (int i = 0; i < ::Tables::MagicPrefix.size() && prefix.empty(); i++) {
		std::string key = ::Tables::MagicPrefix.entryAt(i)->getString("Name");
		if (!key.empty()) {
			prefix = StatDescriptions::GetString(key);
			link.prefix = (unsigned int)i + 1;
		}
	}
	for (int i = 0; i < ::Tables::MagicSuffix.size() && suffix.empty(); i++) {
		std::string key = ::Tables::MagicSuffix.entryAt(i)->getString("Name");
		if (!key.empty()) {
			suffix = StatDescriptions::GetString(key);
			link.suffix = (unsigned int)i + 1;
		}
	}
	REQUIRE(!prefix.empty());
	REQUIRE(!suffix.empty());
	CHECK(LinkDescribe::Name(link, Fixture()) == prefix + " " + ring + " " + suffix);
}

TEST_CASE("a personalised link carries its owner's name") {
	Link link = Shako();
	link.personalName = "Adam";
	CHECK(LinkDescribe::Name(link, Fixture()) == "Adam's Harlequin Crest");
}

TEST_CASE("a set link lists its set") {
	Link link;
	link.base = Base("uap");
	link.quality = ITEM_QUALITY_SET;
	link.identified = true;
	link.row = 0;
	CHECK(LinkDescribe::Name(link, Fixture()) == "Civerb's Ward");
	CHECK(LinkDescribe::Color(link) == Green);
	CHECK(Has(LinkDescribe::Tooltip(link, Fixture()), "Civerb's Vestments"));
}

TEST_CASE("a link's stats read as the game words a finished item") {
	SUBCASE("enhanced damage is one line where the percentages agree") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_maxdamage_percent"), 0, 200),
			Stat(StatId("item_mindamage_percent"), 0, 200) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+200% Enhanced damage");
	}

	SUBCASE("and a line each where they do not") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_maxdamage_percent"), 0, 30),
			Stat(StatId("item_mindamage_percent"), 0, 20) });
		CHECK(lines.size() == 2);
	}

	SUBCASE("damage held as two stats is one line") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("firemindam"), 0, 10), Stat(StatId("firemaxdam"), 0, 40) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "Adds 10-40 fire damage");

		lines = StatLines({
			Stat(StatId("firemindam"), 0, 7), Stat(StatId("firemaxdam"), 0, 7) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+7 fire damage");
	}

	SUBCASE("poison is a total over its duration") {
		// 154 damage over 3 seconds: 75 frames at 526/256 a frame.
		std::vector<std::string> lines = StatLines({
			Stat(StatId("poisonmindam"), 0, 526), Stat(StatId("poisonmaxdam"), 0, 526),
			Stat(59, 0, 75) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+154 poison damage over 3 seconds");
	}

	SUBCASE("charges read their level, skill and both counts") {
		// Level 8 Venom, skill 278, with 9 of 20 charges.
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_charged_skill"), (278 << 6) | 8, (20 << 8) | 9) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "Level 8 Venom (9/20 Charges)");
	}

	SUBCASE("a chance to cast reads its chance, level and skill") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_skillonhit"), (54 << 6) | 3, 10) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0].find("10%") != std::string::npos);
		CHECK(lines[0].find("level 3") != std::string::npos);
		CHECK(lines[0].find("Teleport") != std::string::npos);
	}

	SUBCASE("life and mana are held in 256ths") {
		std::vector<std::string> lines = StatLines({ Stat(StatId("maxmana"), 0, 7 << 8) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+7 to Mana");
	}

	SUBCASE("poison from two sources lasts the mean of their lengths") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("poisonmindam"), 0, 374), Stat(StatId("poisonmaxdam"), 0, 374),
			Stat(59, 0, 100), Stat(326, 0, 2) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+73 poison damage over 2 seconds");
	}

	SUBCASE("ends the wrong way round are two lines") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("mindamage"), 0, 4), Stat(StatId("maxdamage"), 0, 1) });
		CHECK(lines.size() == 2);
	}

	SUBCASE("two handed damage beside one handed is worded once") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("mindamage"), 0, 2), Stat(StatId("secondary_mindamage"), 0, 2) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+2 to Minimum Damage");
	}

	SUBCASE("a class's skills name the class") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_addclassskills"), 1, 2) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+2 to Sorceress Skill Levels");
	}

	SUBCASE("a skill tab names the tab and its class") {
		// The Sorceress's fire tab: class 1, tab 0.
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_addskill_tab"), (1 << 3) | 0, 3) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+3 to Fire Skills (Sorceress Only)");
	}

	SUBCASE("a single skill names the skill and its class") {
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_singleskill"), 54, 1) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0] == "+1 to Teleport (Sorceress Only)");
	}

	SUBCASE("a stat per character level reads its rate") {
		// item_hp_perlevel is held in eighths of a point of life, and life in
		// 256ths: 12 eighths is 1.5 a level.
		std::vector<std::string> lines = StatLines({
			Stat(StatId("item_hp_perlevel"), 0, 12 << 8) });
		REQUIRE(lines.size() == 1);
		CHECK(lines[0].find("1.50") != std::string::npos);
	}
}

TEST_CASE("no random link takes the description out of bounds") {
	Fixture();
	std::vector<unsigned int> stats;
	for (int i = 0; i < ::Tables::ItemStatCost.size(); i++) {
		JSONObject* entry = ::Tables::ItemStatCost.entryAt(i);
		if (entry)
			stats.push_back((unsigned int)atoi(entry->getString("ID").c_str()));
	}
	REQUIRE(stats.size() > 100);
	LinkFuzz::Report report = LinkFuzz::Run(Fixture(), stats, 20261205, 20);
	CHECK(report.links == 200);
	CHECK(report.lines > report.links);
	for (size_t i = 0; i < report.failures.size(); i++)
		FAIL_CHECK(report.failures[i]);
	MESSAGE("lines " << report.lines << ", longest name " << report.longestName <<
		", longest line " << report.longestLine);
}

TEST_CASE("stats of equal priority are listed in the order the game walks them") {
	// The game walks stats in its qsort's order, each stat's sub indexes lowest
	// first, and shows the last walked at the top.
	std::vector<unsigned int> walk = LinkDescribe::StatWalk();
	REQUIRE(walk.size() > 100);
	Link link;
	link.base = Base("amu");
	link.quality = ITEM_QUALITY_NORMAL;
	link.identified = true;
	unsigned int skill = StatId("item_singleskill");
	link.stats.push_back(Stat{ skill, 54, 1 });
	link.stats.push_back(Stat{ skill, 36, 2 });
	std::vector<std::string> lines = Texts(LinkDescribe::Tooltip(link, Fixture()));
	std::vector<std::string>::iterator teleport =
		std::find(lines.begin(), lines.end(), "+1 to Teleport (Sorceress Only)");
	std::vector<std::string>::iterator fireBolt =
		std::find(lines.begin(), lines.end(), "+2 to Fire Bolt (Sorceress Only)");
	REQUIRE(teleport != lines.end());
	REQUIRE(fireBolt != lines.end());
	CHECK(teleport < fireBolt);
}