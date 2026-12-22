#include "doctest.h"
#include <algorithm>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>
#include "../BH/Constants.h"
#include "../BH/ItemTables.h"
#include "CaptureFormat.h"
#include "FilterContext.h"
#include "ItemFacts.h"
#include "ItemFactsPacket.h"
#include "ItemFilter.h"
#include "ItemForge.h"
#include "ItemForgeImport.h"
#include "RuleFixture.h"
#include "RuleIndex.h"

/*
 * Judging the items a session recorded, and checking the answers against the
 * ones it recorded.
 *
 * Each case is a whole decision put back together: the bytes that arrived, the
 * tables they were read against, the rules in force, the world the character
 * was in, and what the filter concluded. Given the first four, the fifth has to
 * come out again.
 *
 * This is the check the rest of the item filter's rework was for. Every step of
 * it was made to keep behaviour and verified by nothing but the compiler and
 * reading; these are the recorded decisions of a filter that had not been
 * touched yet.
 */

using CaptureFormat::Fields;
using CaptureFormat::ParseLine;

namespace {

class FixtureTables : public ItemFactsPacket::Tables {
public:
	void AddStat(unsigned int at, const StatProperties& stat) {
		if (widths.size() <= at) {
			widths.resize(at + 1);
			present.resize(at + 1, false);
		}
		widths[at] = stat;
		present[at] = true;
	}

	void AddItem(const std::string& code, const ItemAttributes& item) {
		items[code] = item;
		rows[code] = &items[code];
	}

	const std::map<std::string, ItemAttributes*>& Rows() const { return rows; }

	ItemAttributes* Attributes(const char* code) const override {
		std::map<std::string, ItemAttributes>::const_iterator found = items.find(code);
		return (found == items.end()) ? NULL
			: const_cast<ItemAttributes*>(&found->second);
	}

	StatProperties* Stat(unsigned int stat) const override {
		if (stat >= widths.size() || !present[stat])
			return NULL;
		return const_cast<StatProperties*>(&widths[stat]);
	}

private:
	std::vector<StatProperties> widths;
	std::vector<bool> present;
	std::map<std::string, ItemAttributes> items;
	std::map<std::string, ItemAttributes*> rows;
};

class SilentPacketDiagnostics : public ItemFactsPacket::Diagnostics {};

// The character's own stats. Only the level is recorded, and no rule kept in
// the fixtures asks for anything else: CHARSTAT appears in none of them.
class RecordedCharStats : public StatSource {
public:
	explicit RecordedCharStats(unsigned int level) : level(level) {}

	int Stat(unsigned int stat, unsigned int sub) const override {
		return (stat == STAT_LEVEL) ? (int)level : 0;
	}

	const std::vector<StatEntry>& Stats() const override { return none; }

private:
	unsigned int level;
	std::vector<StatEntry> none;
};

// A rule set as it was read, filed as the game files one.
struct RuleSet {
	std::vector<Rule*> all;
	RuleIndex index;

	explicit RuleSet(const FixtureTables& tables) :
		index(std::make_shared<ItemBases>(tables.Rows())) {}

	~RuleSet() {
		for (unsigned int i = 0; i < all.size(); i++) {
			for (unsigned int c = 0; c < all[i]->conditions.size(); c++)
				delete all[i]->conditions[c];
			delete all[i];
		}
	}
};

class CountingFilterDiagnostics : public ItemFilterDiagnostics {
public:
	CountingFilterDiagnostics() : ignored(0) {}
	void IgnoredToken(const std::string& token) override { ignored++; }
	void UnreadableValue(const std::string& token) override { ignored++; }
	int ignored;
};

std::vector<Fields> ReadFixture(const std::string& name) {
	std::vector<Fields> records;
	std::ifstream file("BHTests/fixtures/" + name);
	REQUIRE_MESSAGE(file.is_open(),
		"fixture not found, run the tests from the repository root: " << name);
	std::string line;
	while (std::getline(file, line)) {
		if (!line.empty() && line[line.length() - 1] == '\r')
			line.erase(line.length() - 1);
		if (!line.empty())
			records.push_back(ParseLine(line));
	}
	return records;
}

void LoadTables(FixtureTables& tables) {
	std::vector<Fields> records = ReadFixture("tables.txt");
	for (unsigned int i = 0; i < records.size(); i++) {
		const Fields& r = records[i];
		if (r.type == "statwidths") {
			StatProperties stat;
			stat.name = r.Text("name");
			stat.saveBits = (unsigned char)r.Number("saveBits");
			stat.saveParamBits = (unsigned char)r.Number("saveParamBits");
			stat.saveAdd = (unsigned char)r.Number("saveAdd");
			stat.op = (unsigned char)r.Number("op");
			stat.sendParamBits = (unsigned char)r.Number("sendParamBits");
			stat.ID = (unsigned short)r.Number("at");
			tables.AddStat((unsigned int)r.Number("at"), stat);
		} else if (r.type == "itemattrs") {
			ItemAttributes item;
			std::string code = r.Text("code");
			item.name = r.Text("name");
			item.category = r.Text("category");
			for (int c = 0; c < 4; c++)
				item.code[c] = (c < (int)code.length()) ? code[c] : 0;
			item.width = (unsigned char)r.Number("width");
			item.height = (unsigned char)r.Number("height");
			item.stackable = (unsigned char)r.Number("stackable");
			item.useable = (unsigned char)r.Number("useable");
			item.throwable = (unsigned char)r.Number("throwable");
			item.itemLevel = (unsigned char)r.Number("itemLevel");
			item.unusedFlags = 0;
			item.flags = (unsigned int)r.Number("flags");
			item.flags2 = (unsigned int)r.Number("flags2");
			item.qualityLevel = (unsigned char)r.Number("qualityLevel");
			item.magicLevel = (unsigned char)r.Number("magicLevel");
			tables.AddItem(code, item);
		}
	}
}

// Reads a rule the way the game does, and files it the same way.
void AddRule(RuleSet& set, const std::string& condition, const std::string& action,
		unsigned int index, const ItemFilterSettings& settings) {
	// Reading a rule is not reentrant: the parser tracks whether the last thing
	// it saw was an operand in a global, so that it can put in the AND between
	// two conditions written side by side. Every rule starts afresh.
	LastConditionType = CT_None;

	std::vector<Condition*> raw;
	std::string token;
	std::string text = condition;
	std::size_t at = 0;
	while (at <= text.length()) {
		std::size_t space = text.find(' ', at);
		if (space == std::string::npos)
			space = text.length();
		token = text.substr(at, space - at);
		at = space + 1;
		if (!token.empty())
			Condition::BuildConditions(raw, token, settings);
	}

	std::string actionText = action;
	Rule* rule = new Rule(raw, &actionText);
	rule->action.index = index;
	set.all.push_back(rule);
	set.index.File(rule);
}

// What the lists given decide about an item, for comparing with what others do.
struct Decision {
	RuleMatch match;
	std::vector<const Action*> names;
	std::vector<const Action*> descriptions;

	Decision(const FiledRules& rules, const ItemFacts& facts, const FilterContext& context) :
		match(MatchRules(rules.Deciding(), facts, context, 3)),
		names(MatchingActions(rules.name, facts, context, PING_LEVEL_ALL)),
		descriptions(MatchingActions(rules.description, facts, context, PING_LEVEL_ALL)) {}

	bool operator==(const Decision& other) const {
		return match.keepIndex == other.match.keepIndex &&
			match.ignoreIndex == other.match.ignoreIndex &&
			match.blocked == other.match.blocked && match.showOnMap == other.match.showOnMap &&
			match.noTracking == other.match.noTracking && match.color == other.match.color &&
			match.pingLevel == other.match.pingLevel &&
			match.mapActions == other.match.mapActions && names == other.names &&
			descriptions == other.descriptions;
	}
};

}  // namespace

TEST_CASE("every recorded decision is reached again") {
	FixtureTables tables;
	LoadTables(tables);
	SilentPacketDiagnostics packetDiagnostics;
	ItemFactsPacket::Reader reader(tables, packetDiagnostics, true);

	CountingFilterDiagnostics filterDiagnostics;
	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;
	settings.diagnostics = &filterDiagnostics;

	std::vector<Fields> records = ReadFixture("filter-cases.txt");

	std::map<std::string, RuleSet*> ruleSets;
	std::map<std::string, unsigned int> ruleCounts;
	RuleSet* current = NULL;
	Fields header;
	int replayed = 0, blockedSeen = 0, shownSeen = 0;

	for (unsigned int i = 0; i < records.size(); i++) {
		const Fields& r = records[i];

		if (r.type == "rule") {
			std::string set = r.Text("set");
			if (!ruleSets.count(set)) {
				ruleSets[set] = new RuleSet(tables);
				ruleCounts[set] = 0;
			}
			AddRule(*ruleSets[set], r.Text("condition"), r.Text("action"),
				ruleCounts[set]++, settings);
			continue;
		}

		if (r.type == "header") {
			REQUIRE(ruleSets.count(r.Text("ruleSet")) == 1);
			current = ruleSets[r.Text("ruleSet")];
			header = r;
			continue;
		}

		if (r.type != "drop")
			continue;
		REQUIRE(current != NULL);

		// The item, read back out of the bytes that carried it.
		std::string packet = r.Text("packet");
		std::vector<unsigned char> buffer(packet.length() + 256, 0);
		for (std::size_t b = 0; b < packet.length(); b++)
			buffer[b] = (unsigned char)packet[b];

		ItemFacts facts = {};
		ItemFactsPacket::PacketStats stats(facts);
		facts.stats = &stats;
		if (!reader.Read(&buffer[0], &facts))
			continue;	// the game did not judge what it could not read either

		// Where it landed. The game works this out from the item's position
		// against the rooms it holds, which a recording has no copy of, so the
		// answer it reached is recorded alongside the item.
		facts.areaId = (unsigned int)r.Number("areaId");
		facts.areaLevel = (unsigned int)r.Number("areaLevel");

		// The world it landed in.
		RecordedCharStats charStats((unsigned int)r.Number("charLevel"));
		FilterContext context = {};
		context.charClass = (unsigned int)r.Number("charClass");
		context.charLevel = (unsigned int)r.Number("charLevel");
		context.charFlags = (unsigned int)r.Number("charFlags");
		context.difficulty = (unsigned int)r.Number("difficulty");
		context.filterLevel = (unsigned int)header.Number("filterLevel");
		context.charStats = &charStats;

		RuleMatch match = MatchRules(current->index.For(facts).Deciding(), facts, context,
			(unsigned int)header.Number("pingLevel"));

		INFO("item " << r.Text("code") << " at drop " << i
			<< ", area " << r.Number("areaId"));
		CHECK((long long)match.keepIndex == r.Number("keepIndex"));

		/*
		 * The filter that made these recordings stopped looking for a rule
		 * wanting the item hidden as soon as something had kept it, so where
		 * that happened the recording holds no answer to compare against: the
		 * absent index means it never looked, not that nothing matched. Where
		 * it did look, the same rule has to be found.
		 *
		 * What the two conclude about the item is checked either way, below.
		 */
		if (r.Number("keepIndex") == NO_RULE_MATCH)
			CHECK((long long)match.ignoreIndex == r.Number("ignoreIndex"));

		CHECK(match.blocked == r.Boolean("blocked"));
		CHECK(match.showOnMap == r.Boolean("showOnMap"));
		CHECK(match.noTracking == r.Boolean("noTracking"));
		CHECK((long long)match.color == r.Number("color"));
		CHECK((long long)match.pingLevel == r.Number("pingLevel"));

		replayed++;
		if (r.Boolean("blocked"))
			blockedSeen++;
		if (r.Boolean("showOnMap"))
			shownSeen++;
	}

	// A rule the parser did not understand would judge items differently from
	// the filter that recorded them, and quietly.
	CHECK(filterDiagnostics.ignored == 0);

	// Worth asserting rather than assuming: a replay that silently stopped
	// reading items would pass every check above by doing nothing.
	CHECK(replayed > 800);
	CHECK(blockedSeen > 100);
	CHECK(shownSeen > 100);

	for (std::map<std::string, RuleSet*>::iterator it = ruleSets.begin();
			it != ruleSets.end(); ++it)
		delete it->second;
}

namespace {

// A recorded drop put back together, and the world it landed in.
struct Drop {
	std::string code;
	ItemFacts facts;
	ItemFactsPacket::PacketStats stats;
	RecordedCharStats charStats;
	FilterContext context;

	explicit Drop(const Fields& r) : code(r.Text("code")), facts(), stats(facts),
			charStats((unsigned int)r.Number("charLevel")), context() {
		facts.stats = &stats;
		context.charClass = (unsigned int)r.Number("charClass");
		context.charLevel = (unsigned int)r.Number("charLevel");
		context.charFlags = (unsigned int)r.Number("charFlags");
		context.difficulty = (unsigned int)r.Number("difficulty");
		context.charStats = &charStats;
	}

private:
	Drop(const Drop&);
	Drop& operator=(const Drop&);
};

std::vector<std::unique_ptr<Drop>> ReadDrops(const FixtureTables& tables) {
	SilentPacketDiagnostics diagnostics;
	ItemFactsPacket::Reader reader(tables, diagnostics, true);
	std::vector<std::unique_ptr<Drop>> drops;
	for (const Fields& r : ReadFixture("filter-cases.txt")) {
		if (r.type != "drop")
			continue;
		std::string packet = r.Text("packet");
		std::vector<unsigned char> buffer(packet.begin(), packet.end());
		buffer.resize(packet.length() + 256, 0);
		std::unique_ptr<Drop> drop(new Drop(r));
		if (!reader.Read(&buffer[0], &drop->facts))
			continue;
		drop->facts.areaId = (unsigned int)r.Number("areaId");
		drop->facts.areaLevel = (unsigned int)r.Number("areaLevel");
		drops.push_back(std::move(drop));
	}
	return drops;
}

// Each drop is judged at two of the filter levels, taking turns so that every
// level has its share of them.
const unsigned int FilterLevels = 6;
const unsigned int LevelsApart = 3;

}  // namespace

TEST_CASE("The shipped filter decides the same whether or not its rules are looked up by item") {
	FixtureTables tables;
	LoadTables(tables);
	RuleList shipped;
	shipped.AddShipped();
	RuleIndex index(std::make_shared<ItemBases>(tables.Rows()));
	for (Rule* rule : shipped.Rules())
		index.File(rule);

	unsigned int turn = 0;
	int judged = 0, named = 0, leftOut = 0;
	size_t most = 0;
	for (const std::unique_ptr<Drop>& drop : ReadDrops(tables)) {
		ItemFacts& facts = drop->facts;
		FilterContext& context = drop->context;
		const FiledRules& filed = index.For(facts);
		REQUIRE(&filed != &index.Every());
		most = (std::max)(most, filed.name.size());

		// As it dropped, and as it is once identified.
		for (int pass = 0; pass < 2; pass++, facts.identified = true) {
			for (unsigned int level = turn++ % LevelsApart; level < FilterLevels;
					level += LevelsApart) {
				context.filterLevel = level;
				const Decision whole(index.Every(), facts, context);
				if (!(Decision(filed, facts, context) == whole))
					FAIL_CHECK("item " << drop->code << ", filter level " << level
						<< ", identified " << facts.identified);
				judged++;
				if (!whole.names.empty())
					named++;
			}
		}

		// Every rule on its own, since a walk can stop before it gets to one that
		// was left out.
		for (Rule* rule : index.Every().name)
			if (rule->Evaluate(facts, context) &&
					std::find(filed.name.begin(), filed.name.end(), rule) == filed.name.end())
				leftOut++;
	}
	CHECK(leftOut == 0);
	CHECK(judged > 5000);
	CHECK(named > 2500);
	// What the index is for: most of the rules are never looked at.
	CHECK(most * 5 < index.Every().name.size());
}

TEST_CASE("The Forge decides the same whether or not its rules are looked up by item") {
	FixtureTables tables;
	LoadTables(tables);
	ItemFilterSettings settings;
	settings.statMax = 512;
	settings.skillMax = 512;

	// The shipped filter brought in whole, which is as many rules as anyone has.
	std::ifstream file("Packaging/BH.cfg", std::ios::binary);
	REQUIRE(file.is_open());
	std::stringstream text;
	text << file.rdbuf();
	ItemForge::Filter filter = ItemForge::Defaults();
	std::vector<ItemForge::ImportEntry> entries = ItemForge::ReadImport(text.str(), filter,
		std::map<std::string, std::string>(), settings);
	REQUIRE(ItemForge::AddImport(filter, entries, -1, "BH.cfg", true).rules > 2500);

	ItemForge::Compiled every(filter, settings);
	settings.bases = std::make_shared<ItemBases>(tables.Rows());
	ItemForge::Compiled lookedUp(filter, settings);

	unsigned int turn = 0;
	int judged = 0, claimed = 0, parts = 0;
	for (const std::unique_ptr<Drop>& drop : ReadDrops(tables)) {
		ItemFacts& facts = drop->facts;
		for (int pass = 0; pass < 2; pass++, facts.identified = true) {
			for (unsigned int level = turn++ % LevelsApart; level < FilterLevels;
					level += LevelsApart) {
				drop->context.filterLevel = level;
				const ItemForge::Verdict whole = every.Judge(facts, drop->context);
				const ItemForge::Verdict found = lookedUp.Judge(facts, drop->context);
				if (found.claimed != whole.claimed || found.group != whole.group ||
						found.rule != whole.rule || found.hide != whole.hide ||
						found.label != whole.label || found.description != whole.description ||
						found.nameParts != whole.nameParts)
					FAIL_CHECK("item " << drop->code << ", filter level " << level
						<< ", identified " << facts.identified);
				judged++;
				claimed += whole.claimed;
				parts += !whole.nameParts.empty();
			}
		}
	}
	CHECK(judged > 5000);
	CHECK(claimed > 2500);
	CHECK(parts > 500);
}
