#include "doctest.h"
#include <memory>
#include <string>
#include <vector>
#include "Drawing/MapIcon/MapIcon.h"
#include "FilterContext.h"
#include "ItemFacts.h"
#include "ItemFilter.h"
#include "ItemForge.h"
#include "ItemForgeCodec.h"
#include "ItemTables.h"

/*
 * The item filter the Forge edits: which rule claims an item, the look the
 * rule and its tier give it between them, what it comes to be called, and how
 * all of that is kept in a file.
 */

using namespace ItemForge;

namespace {

// An item with no stats at all, for the conditions that ask after one.
struct NoStats : StatSource {
	std::vector<StatEntry> none;
	int Stat(unsigned int stat, unsigned int sub) const override { return 0; }
	const std::vector<StatEntry>& Stats() const override { return none; }
};

// An item a condition can ask anything of, and what it points at.
struct Item {
	ItemAttributes attrs;
	NoStats stats;
	ItemFacts facts;

	Item(const char* code, unsigned int quality, unsigned int level) : attrs(), facts() {
		facts.attrs = &attrs;
		facts.stats = &stats;
		facts.code[0] = code[0];
		facts.code[1] = code[1];
		facts.code[2] = code[2];
		facts.quality = quality;
		facts.level = (unsigned char)level;
	}

	private:
		Item(const Item&);
		Item& operator=(const Item&);
};

ItemFilterSettings Settings() {
	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	return settings;
}

Verdict Judge(const Filter& filter, const ItemFacts& facts) {
	Compiled compiled(filter, Settings());
	FilterContext context = {};
	return compiled.Judge(facts, context);
}

ItemForge::Rule For(const std::string& condition) {
	ItemForge::Rule rule;
	rule.condition = condition;
	return rule;
}

Group GroupOf(const std::string& name, const std::vector<ItemForge::Rule>& rules) {
	Group group;
	group.name = name;
	group.rules = rules;
	return group;
}

NamePart NamePartFor(const std::string& condition, NameChange change, const std::string& text) {
	NamePart part;
	part.condition = condition;
	part.change = change;
	part.text = text;
	return part;
}

Tier TierNamed(const std::string& name, const std::string& label, unsigned int pingLevel) {
	Tier tier;
	tier.name = name;
	tier.look.label = label;
	tier.look.pingLevel = pingLevel;
	tier.look.notify = 8;
	tier.look.marker.icon = MapIcon::Square;
	tier.look.marker.fillColor = 0x60;
	return tier;
}

}  // namespace

TEST_CASE("An item no rule matches is left to the older filter") {
	Item ring("rin", ITEM_QUALITY_MAGIC, 30);

	Filter filter;
	CHECK_FALSE(Judge(filter, ring.facts).claimed);

	filter.groups.push_back(GroupOf("Uniques", { For("UNI") }));
	CHECK_FALSE(Judge(filter, ring.facts).claimed);
	CHECK_FALSE(Judge(Defaults(), ring.facts).claimed);
}

TEST_CASE("The first rule an item matches claims it, through the groups in order") {
	Item ring("rin", ITEM_QUALITY_UNIQUE, 30);

	Filter filter;
	filter.groups.push_back(GroupOf("Amulets", { For("amu") }));
	filter.groups.push_back(GroupOf("Rings", { For("ILVL>80"), For("rin"), For("UNI") }));
	filter.groups.push_back(GroupOf("Uniques", { For("UNI") }));

	Verdict verdict = Judge(filter, ring.facts);
	REQUIRE(verdict.claimed);
	CHECK(verdict.group == 1);
	CHECK(verdict.rule == 1);
	CHECK_FALSE(verdict.hide);
}

TEST_CASE("A rule with no condition claims every item") {
	Item ring("rin", ITEM_QUALITY_MAGIC, 30);

	Filter filter;
	filter.groups.push_back(GroupOf("Everything", { For("") }));
	CHECK(Judge(filter, ring.facts).claimed);
}

TEST_CASE("A rule that is switched off is passed over, as is a whole group") {
	Item ring("rin", ITEM_QUALITY_UNIQUE, 30);

	Filter filter;
	filter.groups.push_back(GroupOf("Rings", { For("rin"), For("UNI") }));
	filter.groups.push_back(GroupOf("Uniques", { For("UNI") }));

	filter.groups[0].rules[0].enabled = false;
	Verdict verdict = Judge(filter, ring.facts);
	REQUIRE(verdict.claimed);
	CHECK(verdict.group == 0);
	CHECK(verdict.rule == 1);

	filter.groups[0].enabled = false;
	verdict = Judge(filter, ring.facts);
	REQUIRE(verdict.claimed);
	CHECK(verdict.group == 1);

	filter.groups[1].rules[0].enabled = false;
	CHECK_FALSE(Judge(filter, ring.facts).claimed);
}

TEST_CASE("A condition a file holds for a group is asked by each of its rules") {
	std::vector<Group> groups;
	REQUIRE(GroupsFromJson(R"([{"name": "High", "condition": "ILVL>85 OR UNI", "rules": [
		{"condition": "rin"}, {"condition": "amu OR jew"}, {}]}])", groups));
	REQUIRE(groups.size() == 1);
	REQUIRE(groups[0].rules.size() == 3);
	CHECK(groups[0].rules[0].condition == "(ILVL>85 OR UNI) rin");
	CHECK(groups[0].rules[1].condition == "(ILVL>85 OR UNI) (amu OR jew)");
	CHECK(groups[0].rules[2].condition == "ILVL>85 OR UNI");

	// Written again it is the rules', and reads back as it was.
	Filter held, again;
	held.groups = groups;
	Normalize(held);
	REQUIRE(GroupsFromJson(GroupsToJson(held.groups), again.groups));
	Normalize(again);
	CHECK(again == held);

	// One that cannot be read leaves its rules unreadable, as it left them
	// matching nothing.
	REQUIRE(GroupsFromJson(R"([{"name": "Broken", "condition": "(UNI", "rules": [
		{"condition": "rin"}]}])", groups));
	Filter filter;
	filter.groups = groups;
	Compiled compiled(filter, Settings());
	REQUIRE(compiled.Problems().size() == 1);
	CHECK(compiled.Problems()[0].where == Problem::InRule);
}

TEST_CASE("A rule can hide what it claims") {
	Item ring("rin", ITEM_QUALITY_MAGIC, 30);

	Filter filter;
	filter.groups.push_back(GroupOf("Junk", { For("MAG") }));
	filter.groups[0].rules[0].hide = true;

	Verdict verdict = Judge(filter, ring.facts);
	CHECK(verdict.claimed);
	CHECK(verdict.hide);
}

TEST_CASE("A rule takes its look from its tier, but for the parts it sets itself") {
	Filter filter;
	filter.tiers.push_back(TierNamed("T1", "%ORANGE%T1 %NAME%", 0));

	ItemForge::Rule rule = For("UNI");
	rule.tier = "T1";
	rule.sets = PingLevel | Line;
	rule.look.pingLevel = 2;
	rule.look.marker.line = true;
	rule.look.marker.lineColor = 0x68;
	rule.look.label = "not taken";
	rule.look.notify = NotifyOff;

	Look look = Resolve(filter, rule);
	CHECK(look.label == "%ORANGE%T1 %NAME%");
	CHECK(look.notify == 8);
	CHECK(look.marker.icon == MapIcon::Square);
	CHECK(look.marker.fillColor == 0x60);
	CHECK(look.pingLevel == 2);
	CHECK(look.marker.line);
	CHECK(look.marker.lineColor == 0x68);
}

TEST_CASE("A rule with no tier sets its whole look") {
	Filter filter;
	filter.tiers.push_back(TierNamed("T1", "%ORANGE%T1 %NAME%", 0));

	ItemForge::Rule rule = For("UNI");
	rule.sets = 0;
	rule.look.label = "Mine %NAME%";
	rule.look.pingLevel = 4;
	CHECK(Resolve(filter, rule).label == "Mine %NAME%");
	CHECK(Resolve(filter, rule).pingLevel == 4);
	CHECK(Resolve(filter, rule).marker.icon == MapIcon::None);

	// As is one whose tier is not there to take anything from.
	rule.tier = "Gone";
	filter.groups.push_back(GroupOf("Uniques", { rule }));
	Normalize(filter);
	CHECK(filter.groups[0].rules[0].tier.empty());
	CHECK(filter.groups[0].rules[0].sets == AllParts);
	CHECK(filter.groups[0].rules[0].look.label == "Mine %NAME%");
}

TEST_CASE("The name parts change the name in turn and the label goes around it") {
	Item ring("rin", ITEM_QUALITY_UNIQUE, 30);
	ring.facts.ethereal = true;

	Filter filter;
	filter.tiers.push_back(TierNamed("T1", "%ORANGE%T1 %NAME% <<<", 0));
	filter.nameParts.push_back(NamePartFor("UNI", Colour, "gold"));
	filter.nameParts.push_back(NamePartFor("MAG", Colour, "BLUE"));
	filter.nameParts.push_back(NamePartFor("ETH", Prefix, "%DARK_GREEN%Eth "));
	filter.nameParts.push_back(NamePartFor("", Suffix, " [%ILVL%]"));

	ItemForge::Rule rule = For("rin");
	rule.tier = "T1";
	rule.sets = 0;
	filter.groups.push_back(GroupOf("Rings", { rule }));

	Verdict verdict = Judge(filter, ring.facts);
	REQUIRE(verdict.claimed);
	CHECK(verdict.label == "%ORANGE%T1 %DARK_GREEN%Eth %GOLD%%NAME% [%ILVL%] <<<");
	CHECK(verdict.nameParts == std::vector<unsigned int>({ 0, 2, 3 }));

	filter.nameParts[2].enabled = false;
	CHECK(Judge(filter, ring.facts).label == "%ORANGE%T1 %GOLD%%NAME% [%ILVL%] <<<");

	filter.groups[0].rules[0].plainName = true;
	verdict = Judge(filter, ring.facts);
	CHECK(verdict.label == "%ORANGE%T1 %NAME% <<<");
	CHECK(verdict.nameParts.empty());
}

TEST_CASE("A name part that replaces the name leaves nothing of what came before") {
	NamePart rename = NamePartFor("", Replace, "%RED%+ %WHITE%H5");
	CHECK(ApplyNamePart(rename, "%BLUE%%NAME%") == "%RED%+ %WHITE%H5");

	// A colour nothing knows changes nothing.
	CHECK(ApplyNamePart(NamePartFor("", Colour, "PUCE"), "%NAME%") == "%NAME%");
}

TEST_CASE("A name part that goes around the name writes on both sides of it") {
	NamePart around = NamePartFor("", Around, "%RED%<< %NAME% %RED%>>");
	CHECK(ApplyNamePart(around, "%GOLD%%NAME%") == "%RED%<< %GOLD%%NAME% %RED%>>");
	CHECK_FALSE(LosesName(around));

	around.text.clear();
	CHECK(ApplyNamePart(around, "%NAME%") == "%NAME%");
	CHECK_FALSE(LosesName(around));

	around.text = "<< >>";
	CHECK(LosesName(around));
	CHECK_FALSE(LosesName(NamePartFor("", Replace, "H5")));
}

TEST_CASE("What a name part says is carried to what it is turned to") {
	CHECK(CarryText(Prefix, Around, "Eth ") == "Eth %NAME%");
	CHECK(CarryText(Suffix, Around, " (4)") == "%NAME% (4)");
	CHECK(CarryText(Prefix, Around, "") == "%NAME%");
	CHECK(CarryText(Replace, Around, "[%NAME%]") == "[%NAME%]");
	CHECK(CarryText(Colour, Around, "GOLD") == "%GOLD%%NAME%");
	CHECK(CarryText(Colour, Around, "") == "%NAME%");

	CHECK(CarryText(Around, Prefix, "<< %NAME% >>") == "<< ");
	CHECK(CarryText(Around, Suffix, "<< %NAME% >>") == " >>");
	CHECK(CarryText(Around, Replace, "<%NAME%>") == "<>");
	CHECK(CarryText(Around, Colour, "<%NAME%>").empty());

	CHECK(CarryText(Prefix, Suffix, "Eth") == "Eth");
	CHECK(CarryText(Around, Around, "<%NAME%>") == "<%NAME%>");
	CHECK(CarryText(Colour, Prefix, "GOLD").empty());
	CHECK(CarryText(Prefix, Colour, "Eth").empty());
}

TEST_CASE("A label that never says the name is the whole of what the item is called") {
	CHECK(WrapLabel("Token of Absolution", "%GOLD%%NAME%") == "Token of Absolution");
	CHECK(WrapLabel("%NAME% x %NAME%", "N") == "N x N");
	CHECK(WrapLabel("", "%GOLD%%NAME%") == "%GOLD%%NAME%");
}

TEST_CASE("A description is the rule's, then a line from each name part that has one") {
	Item ring("rin", ITEM_QUALITY_UNIQUE, 30);

	Filter filter;
	filter.nameParts.push_back(NamePartFor("UNI", Colour, "GOLD"));
	filter.nameParts.push_back(NamePartFor("rin", Suffix, ""));
	filter.nameParts[1].description = "%GRAY%A ring";
	filter.nameParts.push_back(NamePartFor("amu", Suffix, ""));
	filter.nameParts[2].description = "%GRAY%An amulet";

	ItemForge::Rule rule = For("UNI");
	rule.description = "%WHITE%Keep";
	filter.groups.push_back(GroupOf("Uniques", { rule }));
	CHECK(Judge(filter, ring.facts).description == "%WHITE%Keep%NL%%GRAY%A ring");

	filter.groups[0].rules[0].description.clear();
	CHECK(Judge(filter, ring.facts).description == "%GRAY%A ring");
}

TEST_CASE("A condition that cannot be read matches nothing and is said") {
	Item ring("rin", ITEM_QUALITY_UNIQUE, 30);

	Filter filter;
	filter.groups.push_back(GroupOf("Rings", {
		For("UNI NOTAWORD"),	// passed over by the older filter, leaving UNI
		For("(UNI"),
		For("UNI SK9999>0"),	// dropped by the older filter without a word
		For("UNI"),
	}));
	filter.nameParts.push_back(NamePartFor("ETH OR", Prefix, "Eth "));

	Compiled compiled(filter, Settings());
	FilterContext context = {};
	Verdict verdict = compiled.Judge(ring.facts, context);
	REQUIRE(verdict.claimed);
	CHECK(verdict.rule == 3);
	CHECK(verdict.label == "%NAME%");

	const std::vector<Problem>& problems = compiled.Problems();
	REQUIRE(problems.size() == 4);
	CHECK(problems[0].where == Problem::InRule);
	CHECK(problems[0].index == 0);
	CHECK(problems[0].message == "Not understood: NOTAWORD");
	CHECK(problems[1].message == "A bracket is opened and never closed");
	CHECK(problems[2].index == 2);
	CHECK(problems[2].message == "Part of the condition could not be read");
	CHECK(problems[3].where == Problem::InNamePart);
	CHECK(problems[3].message == "Nothing follows OR");
}

TEST_CASE("Renaming a tier renames every rule's mention of it") {
	Filter filter;
	filter.tiers.push_back(TierNamed("T1", "%NAME%", 0));
	filter.tiers.push_back(TierNamed("T2", "%NAME%", 0));
	ItemForge::Rule rule = For("UNI");
	rule.tier = "T1";
	filter.groups.push_back(GroupOf("Uniques", { rule, rule }));

	CHECK(RulesUsing(filter, "T1") == 2);
	CHECK_FALSE(RenameTier(filter, "T1", "T2"));
	CHECK_FALSE(RenameTier(filter, "T1", "  "));
	CHECK_FALSE(RenameTier(filter, "T9", "Best"));
	CHECK(RenameTier(filter, "T1", " Best "));
	CHECK(filter.tiers[0].name == "Best");
	CHECK(RulesUsing(filter, "Best") == 2);
	CHECK(RulesUsing(filter, "T1") == 0);
}

TEST_CASE("Rules of a tier that is taken out keep the look they had") {
	Filter filter;
	filter.tiers.push_back(TierNamed("T1", "%ORANGE%T1 %NAME%", 3));
	ItemForge::Rule rule = For("UNI");
	rule.tier = "T1";
	rule.sets = Notify;
	rule.look.notify = NotifyOff;
	filter.groups.push_back(GroupOf("Uniques", { rule }));

	Look before = Resolve(filter, filter.groups[0].rules[0]);
	CHECK_FALSE(RemoveTier(filter, "T9"));
	CHECK(RemoveTier(filter, "T1"));
	CHECK(filter.tiers.empty());

	const ItemForge::Rule& kept = filter.groups[0].rules[0];
	CHECK(kept.tier.empty());
	CHECK(kept.sets == AllParts);
	CHECK(Resolve(filter, kept) == before);
	CHECK(kept.look.label == "%ORANGE%T1 %NAME%");
	CHECK(kept.look.notify == NotifyOff);
	CHECK(kept.look.pingLevel == 3);
}

TEST_CASE("A filter is put in one form") {
	Filter filter;
	filter.tiers.push_back(TierNamed(" T1 ", "%NAME%", 40));
	filter.tiers.push_back(TierNamed("T1", "%NAME%", 0));
	filter.tiers.push_back(TierNamed("", "%NAME%", 0));
	filter.tiers[0].look.notify = 99;
	filter.tiers[0].look.marker.size = 99;
	filter.nameParts.push_back(NamePartFor(" ETH ", Colour, " dark_green "));

	ItemForge::Rule rule = For("  UNI  ");
	rule.tier = "T1";
	rule.sets = PingLevel;
	rule.look.pingLevel = 5;
	rule.look.label = "left behind";
	filter.groups.push_back(GroupOf(" Uniques ", { rule }));

	Normalize(filter);
	CHECK(filter.tiers[0].name == "T1");
	CHECK(filter.tiers[0].look.pingLevel == MaxPingLevel);
	CHECK(filter.tiers[0].look.notify == NotifyDefault);
	CHECK(filter.tiers[0].look.marker.size == MapIcon::MaxSize);
	CHECK(filter.tiers[1].name == "T1 2");
	CHECK(filter.tiers[2].name == "Tier 3");
	CHECK(filter.nameParts[0].condition == "ETH");
	CHECK(filter.nameParts[0].text == "DARK_GREEN");
	CHECK(filter.groups[0].name == "Uniques");
	CHECK(filter.groups[0].rules[0].condition == "UNI");
	CHECK(filter.groups[0].rules[0].look.pingLevel == 5);
	CHECK(filter.groups[0].rules[0].look.label == Look().label);

	Filter again = filter;
	Normalize(again);
	CHECK(again == filter);
}

TEST_CASE("A new install has the shipped filter's tiers and base names and no rules") {
	Filter filter = Defaults();
	CHECK(filter.groups.empty());
	REQUIRE(filter.tiers.size() == 6);
	CHECK(filter.tiers[0].name == "T1");
	CHECK(filter.tiers[0].look.label == "%ORANGE%T1 %NAME%");
	// The two best are never silenced by a ping setting.
	CHECK(filter.tiers[0].look.pingLevel == 0);
	CHECK(filter.tiers[1].look.pingLevel == 0);
	CHECK(filter.tiers[2].look.pingLevel == 3);
	CHECK(filter.tiers[5].look.pingLevel == 6);
	CHECK(filter.tiers[0].look.marker.line);
	CHECK_FALSE(filter.tiers[2].look.marker.line);

	// The marker is the 8 pixel box the older filter's %MAP% draws.
	const MapIconStyle& marker = filter.tiers[0].look.marker;
	MapIcon::Rect box = MapIcon::Extent(MapIcon::Rasterize(marker.Icon(), marker.size, 0));
	CHECK(box.width == 8);
	CHECK(box.height == 8);

	// Every condition it starts with is one the filter can read.
	Compiled compiled(filter, Settings());
	CHECK(compiled.Problems().empty());

	Filter again = filter;
	Normalize(again);
	CHECK(again == filter);
}

TEST_CASE("A claimed item is named as the shipped filter's base layer names it") {
	Item ring("rin", ITEM_QUALITY_UNIQUE, 30);
	ring.facts.ethereal = true;

	Filter filter = Defaults();
	ItemForge::Rule rule = For("UNI");
	rule.tier = "T1";
	rule.sets = 0;
	filter.groups.push_back(GroupOf("Uniques", { rule }));

	Verdict verdict = Judge(filter, ring.facts);
	REQUIRE(verdict.claimed);
	CHECK(verdict.label == "%ORANGE%T1 %DARK_GREEN%Eth %GOLD%%NAME%%GOLD%");
	CHECK(verdict.look.notify == 8);
	CHECK(verdict.look.pingLevel == 0);
}

TEST_CASE("The lists are written to the file and read back as they were") {
	Filter filter = Defaults();
	ItemForge::Rule inherits = For("RUNE>28");
	inherits.name = "High runes";
	inherits.tier = "T1";
	inherits.sets = PingLevel | Line | Notify;
	inherits.look.pingLevel = 2;
	inherits.look.marker.line = false;
	inherits.look.marker.lineColor = 0x9B;
	inherits.look.notify = NotifyOff;
	inherits.description = "%WHITE%Keep";
	ItemForge::Rule own = For("UNI rin");
	own.look.label = "%GOLD%Ring %NAME%";
	own.look.marker.icon = MapIcon::Star;
	own.look.marker.size = 5;
	own.look.sound = 12;
	own.look.noTracking = true;
	own.plainName = true;
	ItemForge::Rule hidden = For("MAG");
	hidden.hide = true;
	hidden.enabled = false;

	filter.groups.push_back(GroupOf("Runes", { inherits }));
	filter.groups.push_back(GroupOf("Rest", { own, hidden }));
	filter.groups[1].enabled = false;
	filter.groups[1].locked = true;
	filter.groups[0].rules[0].locked = true;
	filter.nameParts[0].enabled = false;
	filter.nameParts[1].description = "%GRAY%A gem";
	filter.nameParts.push_back(NamePartFor("ETH", Around, "[%NAME%]"));
	Normalize(filter);

	Filter read;
	REQUIRE(TiersFromJson(TiersToJson(filter.tiers), read.tiers));
	REQUIRE(NamePartsFromJson(NamePartsToJson(filter.nameParts), read.nameParts));
	REQUIRE(GroupsFromJson(GroupsToJson(filter.groups), read.groups));
	Normalize(read);
	CHECK(read.tiers == filter.tiers);
	CHECK(read.nameParts == filter.nameParts);
	CHECK(read.groups == filter.groups);
}

TEST_CASE("A rule is written with only the parts of its look it sets") {
	ItemForge::Rule rule = For("RUNE>28");
	rule.tier = "T1";
	rule.sets = PingLevel;
	rule.look.pingLevel = 2;

	CHECK(GroupsToJson({ GroupOf("Runes", { rule }) }) ==
		"[{\"name\":\"Runes\",\"rules\":[{\"condition\":\"RUNE>28\",\"tier\":\"T1\","
		"\"pingLevel\":2}]}]");

	std::vector<Group> groups;
	REQUIRE(GroupsFromJson("[{\"name\":\"Runes\",\"rules\":[{\"condition\":\"RUNE>28\","
		"\"tier\":\"T1\",\"line\":\"drawn\",\"lineColor\":\"0x68\",\"notify\":\"off\"},"
		"\"not a rule\"]}, 7]", groups));
	REQUIRE(groups.size() == 1);
	REQUIRE(groups[0].rules.size() == 1);
	CHECK(groups[0].rules[0].sets == (Line | Notify));
	CHECK(groups[0].rules[0].look.marker.line);
	CHECK(groups[0].rules[0].look.marker.lineColor == 0x68);
	CHECK(groups[0].rules[0].look.notify == NotifyOff);
}

TEST_CASE("A tier's opacities are written only where they are not full, and read back") {
	Tier tier;
	tier.name = "Faded";
	tier.look.marker.icon = MapIcon::Square;
	tier.look.marker.fillOpacity = 75;
	tier.look.marker.line = true;
	tier.look.marker.lineOpacity = 45;
	std::string json = TiersToJson({ tier });
	CHECK(json.find("\"fillOpacity\":75") != std::string::npos);
	CHECK(json.find("borderOpacity") == std::string::npos);
	CHECK(json.find("\"lineOpacity\":45") != std::string::npos);

	std::vector<Tier> read;
	REQUIRE(TiersFromJson(json, read));
	REQUIRE(read.size() == 1);
	CHECK(read[0].look.marker == tier.look.marker);
}

TEST_CASE("A rule takes its opacities from the parts it sets") {
	Look from;
	from.marker.fillOpacity = 50;
	from.marker.lineOpacity = 30;
	Look onto;
	CopyParts(from, Line, onto);
	CHECK(onto.marker.fillOpacity == 100);
	CHECK(onto.marker.lineOpacity == 30);
	CopyParts(from, Icon, onto);
	CHECK(onto.marker.fillOpacity == 50);
}

TEST_CASE("Text that is not a list reads as nothing") {
	std::vector<Tier> tiers(1);
	CHECK_FALSE(TiersFromJson("{\"name\":\"T1\"}", tiers));
	CHECK(tiers.empty());

	std::vector<NamePart> parts(1);
	CHECK_FALSE(NamePartsFromJson("not json", parts));
	CHECK(parts.empty());

	std::vector<Group> groups(1);
	CHECK_FALSE(GroupsFromJson("", groups));
	CHECK(groups.empty());
}

TEST_CASE("A condition read for one filter is not read again for the next") {
	Item ring("rin", ITEM_QUALITY_MAGIC, 30);
	Item unique("rin", ITEM_QUALITY_UNIQUE, 30);
	FilterContext context = {};

	Filter filter;
	filter.groups.push_back(GroupOf("Rings", { For("UNI"), For("MAG"), For("(UNI") }));
	Readings readings;
	std::unique_ptr<Compiled> first(new Compiled(filter, Settings(), &readings));
	CHECK(readings.Size() == 3);

	// One rule more, sharing what the first filter read, judges as one made
	// alone does, and says the same of what cannot be read.
	filter.groups[0].rules.insert(filter.groups[0].rules.begin(), For("MAG ILVL>50"));
	Compiled second(filter, Settings(), &readings);
	Compiled alone(filter, Settings());
	CHECK(readings.Size() == 4);
	CHECK(second.Judge(ring.facts, context).rule == alone.Judge(ring.facts, context).rule);
	CHECK(second.Judge(unique.facts, context).rule == alone.Judge(unique.facts, context).rule);
	REQUIRE(second.Problems().size() == 1);
	CHECK(second.Problems()[0].index == 3);
	CHECK(second.Problems()[0].message == alone.Problems()[0].message);

	// What no filter holds any longer goes as the next is made.
	first.reset();
	filter.groups[0].rules.erase(filter.groups[0].rules.begin() + 1);
	Compiled third(filter, Settings(), &readings);
	CHECK(readings.Size() == 4);
	{
		Filter other;
		other.groups.push_back(GroupOf("Junk", { For("NMAG") }));
		Compiled replaced(other, Settings(), &readings);
	}
	Compiled last(filter, Settings(), &readings);
	CHECK(readings.Size() == 4);
}

TEST_CASE("A filter that knows the bases judges as one that does not") {
	Item ring("rin", ITEM_QUALITY_MAGIC, 30);
	Item amulet("amu", ITEM_QUALITY_MAGIC, 30);
	FilterContext context = {};
	std::map<std::string, ItemAttributes*> rows;
	rows["rin"] = ring.facts.attrs;
	rows["amu"] = amulet.facts.attrs;
	ItemFilterSettings known = Settings();
	known.bases = std::make_shared<ItemBases>(rows);

	Filter filter;
	filter.groups.push_back(GroupOf("Off", { For("rin") }));
	filter.groups[0].enabled = false;
	filter.groups.push_back(GroupOf("On", { For("rin"), For("(rin"), For("amu"), For("rin MAG"),
		For("") }));
	filter.groups[1].rules[0].enabled = false;
	filter.nameParts.clear();
	for (const char* condition : { "amu", "MAG", "rin", "" }) {
		NamePart part;
		part.condition = condition;
		filter.nameParts.push_back(part);
	}
	filter.nameParts[2].enabled = false;

	// Read before the bases were known, and shared with the filter that knows.
	Readings readings;
	Compiled before(filter, Settings(), &readings);
	Compiled shared(filter, known, &readings);
	Compiled alone(filter, known);
	for (Compiled* compiled : { &before, &shared, &alone }) {
		Verdict verdict = compiled->Judge(ring.facts, context);
		CHECK(verdict.group == 1);
		CHECK(verdict.rule == 3);
		CHECK(verdict.nameParts == std::vector<unsigned int>({ 1, 3 }));
		verdict = compiled->Judge(amulet.facts, context);
		CHECK(verdict.rule == 2);
		CHECK(verdict.nameParts == std::vector<unsigned int>({ 0, 1, 3 }));
		// The one rule that names nothing is there for what the others do not.
		ring.facts.quality = ITEM_QUALITY_RARE;
		CHECK(compiled->Judge(ring.facts, context).rule == 4);
		ring.facts.quality = ITEM_QUALITY_MAGIC;
	}
}
