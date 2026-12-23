#include "doctest.h"
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>
#include "BaseFixture.h"
#include "HideGuard.h"
#include "ItemBases.h"
#include "ItemFilter.h"
#include "ItemForge.h"
#include "RuleFixture.h"
#include "RuleIndex.h"

/*
 * What saving the Forge's filter would hide, with the shipped filter behind it.
 */

using namespace HideGuard;

namespace {

struct Unique {
	const char* name;
	const char* base;
	int level;
};

// Every unique of treasure class 87, as UniqueItems.txt has them.
const Unique HighClass[] = {
	{ "Tyrael's Might", "uar", 87 },
	{ "Crown of Ages", "urn", 86 },
	{ "Mang Song's Lesson", "6ws", 86 },
	{ "The Cranium Basher", "7gm", 85 },
	{ "The Grandfather", "7gd", 85 },
	{ "Griffon's Eye", "ci3", 84 },
	{ "Executioner's Justice", "7gi", 83 },
	{ "Templar's Might", "uar", 82 },
	{ "Death's Fathom", "obf", 81 },
	{ "Windforce", "6lw", 80 },
	{ "Shadow Dancer", "uhb", 79 },
	{ "Death Cleaver", "7wa", 78 },
	{ "Gargoyle's Bite", "7ts", 78 },
	{ "Steelrend", "uhg", 78 },
	{ "Stormspire", "7wc", 78 },
	{ "Earthshifter", "7gm", 77 },
	{ "Steel Pillar", "7p7", 77 },
	{ "Death's Web", "7gw", 74 },
	{ "Darkforce Spawn", "nef", 72 },
	{ "Ghostflame", "7bl", 70 },
	{ "Astreon's Iron Ward", "7ws", 68 },
};

// Some of the others, of each grade.
const Unique Lesser[] = {
	{ "Harlequin Crest", "uap", 69 },
	{ "Skin of the Vipermagi", "xea", 37 },
	{ "Guardian Angel", "xlt", 53 },
	{ "Peasant Crown", "xap", 36 },
	{ "The Gnasher", "hax", 7 },
	{ "Deathspade", "axe", 12 },
	{ "Biggin's Bonnet", "cap", 4 },
	{ "Tarnhelm", "skp", 20 },
	{ "Mara's Kaleidoscope", "amu", 80 },
	{ "The Stone of Jordan", "rin", 39 },
	{ "Annihilus", "cm1", 110 },
};

const Unique Pieces[] = {
	{ "Tal Rasha's Adjudication", "amu", 71 },
	{ "Sigon's Visor", "ghm", 9 },
	{ "Sigon's Shelter", "gth", 9 },
	{ "Cleglaw's Tooth", "lsd", 6 },
	{ "Trang-Oul's Guise", "uh9", 71 },
	{ "Guillaume's Face", "xhm", 41 },
};

template <size_t Count>
void AddSources(std::vector<Catalogue::Source>& sources, const Unique (&each)[Count]) {
	for (const Unique& unique : each) {
		Catalogue::Source source;
		source.name = unique.name;
		source.baseCode = unique.base;
		source.level = unique.level;
		sources.push_back(source);
	}
}

struct Tables {
	std::map<std::string, ItemAttributes*> bases;
	std::map<std::string, ItemAttributes> tokens;
	std::vector<Catalogue::Source> uniques, sets;

	Tables() {
		for (std::pair<const std::string, ItemAttributes>& base : BaseFixture::Bases())
			bases[base.first] = &base.second;
		// A key, an organ and the token, of which the fixture has only an essence.
		for (const char* code : { "pk1", "mbr", "toa" }) {
			tokens[code] = *bases.at("bet");
			tokens[code].name = code;
			bases[code] = &tokens[code];
		}
		AddSources(uniques, HighClass);
		AddSources(uniques, Lesser);
		AddSources(sets, Pieces);
	}
};

const Tables& GameTables() {
	static Tables tables;
	return tables;
}

const std::vector<Probe>& AllProbes() {
	static std::vector<Probe> probes =
		Probes(GameTables().bases, GameTables().uniques, GameTables().sets);
	return probes;
}

ItemForge::Rule Hiding(const std::string& condition) {
	ItemForge::Rule rule;
	rule.enabled = true;
	rule.hide = true;
	rule.condition = condition;
	return rule;
}

ItemForge::Rule Showing(const std::string& condition) {
	ItemForge::Rule rule = Hiding(condition);
	rule.hide = false;
	return rule;
}

ItemForge::Filter Holding(const std::vector<ItemForge::Rule>& rules) {
	ItemForge::Filter filter;
	filter.groups.push_back(ItemForge::Group());
	filter.groups[0].rules = rules;
	return filter;
}

// What the Forge's filter makes of every probe, with the shipped filter for the
// items none of its rules claims.
std::vector<Judged> JudgeAll(const ItemForge::Filter& filter, unsigned int filterLevel) {
	static RuleList shipped;
	static std::shared_ptr<ItemBases> known;
	static RuleIndex index;
	if (!known) {
		known = std::make_shared<ItemBases>(GameTables().bases);
		index = RuleIndex(known);
		shipped.AddShipped();
		for (Rule* rule : shipped.Rules())
			index.File(rule);
	}

	ItemFilterSettings settings;
	settings.statMax = settings.skillMax = 512;
	settings.bases = known;
	ItemForge::Compiled compiled(filter, settings);
	REQUIRE(compiled.Problems().empty());

	std::vector<Judged> judged;
	for (const Probe& probe : AllProbes()) {
		const ItemFacts& facts = probe.sample->Facts();
		FilterContext context = probe.sample->Context();
		context.filterLevel = filterLevel;
		ItemForge::Verdict verdict = compiled.Judge(facts, context);
		judged.push_back(verdict.claimed ?
			Judged(verdict.hide, true, verdict.group, verdict.rule) :
			Judged(MatchRules(index.For(facts).Deciding(), facts, context, 6).blocked,
				false, 0, 0));
	}
	return judged;
}

Losses OfSaving(const ItemForge::Filter& now, const ItemForge::Filter& next,
		unsigned int filterLevel = 1) {
	return Weigh(AllProbes(), JudgeAll(now, filterLevel), JudgeAll(next, filterLevel));
}

// What a first rule that hides what a condition asks would lose.
Losses OfHiding(const std::string& condition, unsigned int filterLevel = 1) {
	static std::map<unsigned int, std::vector<Judged>> withNone;
	if (!withNone.count(filterLevel))
		withNone[filterLevel] = JudgeAll(ItemForge::Filter(), filterLevel);
	return Weigh(AllProbes(), withNone[filterLevel],
		JudgeAll(Holding({ Hiding(condition) }), filterLevel));
}

// Made up probes with nothing behind them but what kind they are, for the
// arithmetic alone.
std::vector<Probe> Bare(unsigned int kind, bool prized, unsigned int count) {
	std::vector<Probe> probes;
	for (unsigned int i = 0; i < count; i++) {
		Probe probe;
		probe.kind = kind;
		probe.prized = prized;
		probe.name = "Item " + std::to_string(i + 1);
		probes.push_back(std::move(probe));
	}
	return probes;
}

std::vector<Judged> FirstHidden(size_t count, unsigned int hidden) {
	std::vector<Judged> judged(count);
	for (unsigned int i = 0; i < hidden; i++)
		judged[i] = Judged(true, true, 0, 0);
	return judged;
}

bool Asks(unsigned int kind, unsigned int count, unsigned int hidden) {
	std::vector<Probe> probes = Bare(kind, false, count);
	// Enough else that what is hidden is no good part of everything.
	for (Probe& probe : Bare(Others, false, 10 * count))
		probes.push_back(std::move(probe));
	return Weigh(probes, std::vector<Judged>(probes.size()),
		FirstHidden(probes.size(), hidden)).WorthAsking();
}

}  // namespace

TEST_CASE("Every unique of treasure class 87 is tried, and is prized") {
	std::set<std::string> high;
	for (const Probe& probe : AllProbes()) {
		if (probe.kind != HighUniques)
			continue;
		CHECK(probe.prized);
		high.insert(probe.name);
	}
	for (const Unique& unique : HighClass) {
		INFO(unique.name);
		CHECK(high.erase(unique.name) == 1);
	}
	// Those the presets rank while they are ethereal are all that is left.
	CHECK(high == std::set<std::string>({ "Eth Death Cleaver" }));
}

TEST_CASE("Hiding any one unique of treasure class 87 is worth asking about") {
	for (const Unique& unique : HighClass) {
		INFO(unique.name);
		const Losses losses = OfHiding(std::string(unique.base) + " UNI");
		CHECK(losses.WorthAsking());
		CHECK(losses.kinds[HighUniques].lost >= 1);
	}
	// Two are made on each of these, and only one of a sacred armor's drops at
	// a level under 87.
	CHECK(OfHiding("7gm UNI").kinds[HighUniques].lost == 2);
	CHECK(OfHiding("uar UNI ILVL<87").kinds[HighUniques].names ==
		std::vector<std::string>({ "Templar's Might" }));
}

TEST_CASE("A rule that hides more than was meant is worth asking about") {
	const char* const wide[] = {
		"",						// no condition at all
		"NMAG", "ID", "!ID",	// runes, gems and keys are not magical, and are identified
		"MAG", "RARE",			// charms, jewels, rings and amulets are
		"UNI", "SET", "!UNI", "UNI ELT",
		"ELT", "WEAPON", "!ETH", "SOCK=0", "ILVL<99", "CLVL>1", "NMAG OR NORM",
		"RUNE>0", "rin OR amu", "cm1 OR cm3", "pk1", "mbr", "toa", "jew",
	};
	for (unsigned int filterLevel : { 0u, 1u, 3u }) {
		for (const char* condition : wide) {
			INFO("[" << condition << "] at filter level " << filterLevel);
			CHECK(OfHiding(condition, filterLevel).WorthAsking());
		}
	}
}

TEST_CASE("A rule that hides what filters usually hide is not") {
	const char* const usual[] = {
		"INF", "GOLD<5000", "aqv OR cqv OR key OR isc OR tsc",
		"hp1 OR hp2 OR hp3 OR mp1 OR mp2 OR mp3", "GEM>0 GEM<5", "RUNE>0 RUNE<10",
		"NMAG NORM !ETH SOCK=0", "NMAG WEAPON", "NMAG !RW (NORM OR EXC OR ELT)",
		"MAG !ID WEAPON", "MAG !ID (NORM OR EXC OR ELT)",
		"RARE !ID NORM", "RARE !ID (NORM OR EXC OR ELT)", "hax UNI",
	};
	for (unsigned int filterLevel : { 0u, 1u, 3u }) {
		for (const char* condition : usual) {
			INFO("[" << condition << "] at filter level " << filterLevel);
			CHECK_FALSE(OfHiding(condition, filterLevel).WorthAsking());
		}
	}
}

TEST_CASE("Only what is shown now can be lost") {
	const ItemForge::Filter hiding = Holding({ Hiding("RUNE>0") });
	CHECK(OfSaving(ItemForge::Filter(), hiding).kinds[Runes].lost == 33);

	// Saved once, it is as things are.
	CHECK(OfSaving(hiding, hiding).Lost() == 0);
	const Losses further = OfSaving(hiding, Holding({ Hiding("RUNE>0"), Hiding("jew") }));
	CHECK(further.kinds[Runes].shown == 0);
	CHECK(further.kinds[Runes].lost == 0);
	CHECK(further.kinds[Jewelry].lost == 2);

	// Showing something that was hidden loses nothing.
	CHECK(OfSaving(hiding, ItemForge::Filter()).Lost() == 0);
}

TEST_CASE("What was agreed to is not asked about at a later change") {
	// The Grandfather, and Tyrael's Might.
	const std::string prized = "UNI (7gd OR uar)";
	REQUIRE(OfHiding(prized).WorthAsking());
	const ItemForge::Filter agreed = Holding({ Hiding(prized), Hiding("NMAG tsc") });

	const auto unasked = [&agreed](const std::vector<ItemForge::Rule>& next) {
		const Losses losses = OfSaving(agreed, Holding(next));
		return !losses.WorthAsking() && losses.kinds[HighUniques].lost == 0;
	};
	// Another rule changed, added, put ahead of it or taken away.
	CHECK(unasked({ Hiding(prized), Hiding("NMAG isc") }));
	CHECK(unasked({ Hiding(prized), Hiding("NMAG tsc"), Showing("RUNE>20") }));
	CHECK(unasked({ Hiding("NMAG tsc"), Hiding(prized) }));
	CHECK(unasked({ Hiding(prized) }));

	// The rule itself changed to hide one more is asked about for that one alone.
	const Losses wider = OfSaving(agreed, Holding({ Hiding("UNI (7gd OR uar OR 6lw)"),
		Hiding("NMAG tsc") }));
	CHECK(wider.WorthAsking());
	CHECK(wider.kinds[HighUniques].lost == 1);
	CHECK(wider.kinds[HighUniques].names == std::vector<std::string>{ "Windforce" });
}

TEST_CASE("Taking away the rule that kept an item shown loses it") {
	const ItemForge::Filter kept = Holding({ Showing("RUNE>29"), Hiding("RUNE>0") });
	const ItemForge::Filter gone = Holding({ Hiding("RUNE>0") });
	const Losses losses = OfSaving(kept, gone);
	CHECK(losses.WorthAsking());
	CHECK(losses.kinds[Runes].lost == 4);

	// As does moving it under the one that hides them.
	const Losses moved = OfSaving(kept, Holding({ Hiding("RUNE>0"), Showing("RUNE>29") }));
	CHECK(moved.kinds[Runes].lost == 4);
	CHECK(moved.by.byRule);
	CHECK(moved.by.rule == 0);

	// Where no rule is left to blame, the filter file is what hides it.
	const Losses file = OfSaving(Holding({ Showing("INF") }), ItemForge::Filter(), 3);
	for (const Losses::OfKind& kind : file.kinds)
		CHECK((kind.lost == 0 || !file.by.byRule));
}

TEST_CASE("What is blamed is what hides the most that is prized") {
	const Losses losses = OfSaving(ItemForge::Filter(), Holding({
		Hiding("RARE !ID (NORM OR EXC OR ELT)"), Hiding("GEM>0"), Hiding("RUNE>30") }));
	CHECK(losses.by.byRule);
	CHECK(losses.by.rule == 2);
	CHECK(losses.byOthers);

	const Losses alone = OfHiding("RUNE>30");
	CHECK(alone.by.rule == 0);
	CHECK_FALSE(alone.byOthers);
}

TEST_CASE("What one rule hides is told from what others do") {
	const ItemForge::Filter next = Holding({ Hiding("RUNE>30"), Hiding("RUNE>0"), Hiding("jew") });
	const std::vector<Judged> before = JudgeAll(ItemForge::Filter(), 1), after = JudgeAll(next, 1);
	CHECK(WeighRule(AllProbes(), before, after, 0, 0).kinds[Runes].lost == 3);
	const Losses second = WeighRule(AllProbes(), before, after, 0, 1);
	CHECK(second.kinds[Runes].lost == 30);
	CHECK(second.kinds[Runes].shown == 33);
	CHECK(second.kinds[Jewelry].lost == 0);
	CHECK(WeighRule(AllProbes(), before, after, 0, 3).Lost() == 0);
}

TEST_CASE("Of what is not prized it takes most of a kind, or over half of everything") {
	CHECK_FALSE(Asks(Uniques, 100, 74));
	CHECK(Asks(Uniques, 100, 75));
	CHECK_FALSE(Asks(SetItems, 100, 74));
	CHECK(Asks(SetItems, 100, 75));
	CHECK_FALSE(Asks(Runes, 100, 100));

	const std::vector<Probe> everything = Bare(Others, false, 100);
	const std::vector<Judged> shown(100);
	CHECK_FALSE(Weigh(everything, shown, FirstHidden(100, 50)).WorthAsking());
	CHECK(Weigh(everything, shown, FirstHidden(100, 51)).WorthAsking());
	CHECK_FALSE(Weigh(everything, shown, shown).WorthAsking());

	const std::vector<Probe> prized = Bare(Runes, true, 100);
	CHECK(Weigh(prized, shown, FirstHidden(100, 1)).WorthAsking());
}

TEST_CASE("What is lost is said a line for each kind of it") {
	typedef std::vector<std::string> Said;
	CHECK(Lines(OfHiding("7gd UNI")) == Said({ "1 TC87 unique: The Grandfather" }));
	CHECK(Lines(OfHiding("uar UNI")) ==
		Said({ "2 TC87 uniques: Tyrael's Might and Templar's Might" }));
	CHECK(Lines(OfHiding("7gd UNI OR uap UNI")) ==
		Said({ "1 TC87 unique: The Grandfather", "1 other unique: Harlequin Crest" }));
	CHECK(Lines(OfHiding("uap UNI")) == Said({ "1 unique: Harlequin Crest" }));
	CHECK(Lines(OfHiding("jew")) == Said({ "Rare jewels and magic jewels" }));

	const Said all = Lines(OfHiding(""));
	REQUIRE(all.size() == KindCount);
	CHECK(all[HighUniques] == "Every TC87 unique, including Tyrael's Might and Crown of Ages");
	CHECK(all[Uniques].compare(0, 19, "Every other unique,") == 0);
	CHECK(all[Jewelry] == "Every jewel, ring and amulet");
	CHECK(all[Others].find("other kinds of item") != std::string::npos);

	CHECK(Summary(OfHiding("7gd UNI OR jew")) == "1 TC87 unique, rare jewels and magic jewels");
	CHECK(Summary(OfHiding("RUNE>0")) == "every rune");
	CHECK(Summary(OfHiding("INF")).empty());
}
