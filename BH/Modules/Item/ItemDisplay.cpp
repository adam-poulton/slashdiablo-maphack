#include "ItemDisplay.h"
#include "ItemFactsLive.h"
#include "ItemForgeMatch.h"
#include "ItemSample.h"
#include "Item.h"
#include "RuleIndex.h"
#include "../../Catalogue/Catalogues.h"
#include "../../Catalogue/SetCatalogue.h"
#include "../../Catalogue/UniqueCatalogue.h"
#include "../../D2Helpers.h"
#include "../../StampedCache.h"
#include "../../WholeFile.h"
#include <atomic>
#include <optional>
#include <utility>



std::map<std::string, int> UnknownItemCodes;
vector<pair<string, string>> rules;
static std::vector<int> rule_lines;		// the number of the line each of them is on
map<string, string> condition_group;
static vector<Rule*> RuleList;		// every rule read, which owns them
static RuleIndex filter_rules;		// the same rules, by the items they are for



/*
 * What the rules make of one item, worked out in the halves it is asked for.
 *
 * The map, do-not-block and ignore lists share a walk and are answered
 * together. The name and the description are each held back until something
 * asks, because working one out means going through the game for a price, a
 * required level and a stat, and most of the items looked at here are only ever
 * asked about the automap.
 */
struct ItemVerdict {
	RuleMatch match;

	bool named;
	string given;	// what the game calls the item, before any rule has a say
	string name;

	bool described;
	string description;

	// What the Forge decided, where it was a rule of the Forge's that claimed
	// the item: the label and the description it is to be given.
	ItemForge::Verdict forge;

	ItemVerdict() : named(false), described(false) {}
};

/*
 * What is kept, for as many items as a busy room holds.
 *
 * Wide because two callers want different things at once: every item on the
 * ground is named on every frame, while the automap asks about every item in
 * every room. Sharing one cache between them means one has to be able to run
 * over the other's items without emptying it.
 */
static StampedCache<ItemVerdict> item_verdicts(512);
static unsigned int verdicts_generation = 0;

/*
 * The world, read at most once however much of a verdict is worked out.
 *
 * Read from the running game rather than passed in, so it is only worth reading
 * when something is actually going to be worked out. An item already judged is
 * answered without the game being asked anything.
 */
namespace {
class World {
public:
	const FilterContext &Now() {
		if (!live)
			live.emplace();
		return live->Context();
	}

private:
	std::optional<LiveContext> live;
};
}  // namespace

// An item is the same item to the cache while its unit id and its flags are
// what they were: identifying it, socketing it or making a runeword changes the
// flags, and everything worked out about it is worked out again.
static ItemVerdict &VerdictFor(UnitItemInfo *uInfo, World &world) {
	DWORD id = uInfo->item->dwUnitId;
	DWORD flags = uInfo->item->pItemData->dwFlags;

	ItemVerdict *held = item_verdicts.Find(id, flags);
	if (held)
		return *held;

	ItemVerdict verdict;
	verdict.match = MatchItem(*uInfo->facts, world.Now(), Item::GetPingLevel(),
		&verdict.forge);
	return item_verdicts.Hold(id, flags, std::move(verdict));
}

void ResetItemVerdicts() {
	item_verdicts.Clear();
	verdicts_generation++;
}

unsigned int ItemVerdictsGeneration() {
	return verdicts_generation;
}

/*
 * The Forge's filter in force, made ready to judge by.
 *
 * Made again here, once a frame on the game loop, when the filter in force has
 * changed or the settings a condition is read against have been read again,
 * and nowhere else: a verdict points into the rules it was reached by, and
 * naming an item goes out through the game and back in here, so the rules must
 * not be swapped from under a verdict that is still in hand.
 */
static ItemForge::Shared forge_filter;
static bool forge_enabled = true;
static std::unique_ptr<ItemForge::Matcher> forge_matcher;
static unsigned int forge_matcher_revision = 0;
static bool forge_matcher_stale = true;

/*
 * The Forge's filter as it is being edited, made ready to judge by, for what the
 * Forge shows of it before it is saved: no item in the game is judged by it.
 * Made only while something is unsaved, and only once something is to be
 * judged by it.
 */
static std::unique_ptr<ItemForge::Matcher> edited_matcher;
static unsigned int edited_matcher_revision = 0;
static bool edited_matcher_stale = true;

// The conditions of both, read against held_settings.
static ItemForge::Readings forge_readings;

static void RefreshForgeRules();

/*
 * Forgets what was worked out under a world that has since changed.
 *
 * A verdict is kept against the item it was reached about, and an item is not
 * the only thing a rule reads. CLVL and CRAFTALVL ask how far the character has
 * got, so an item judged before a level-up was judged against something that is
 * no longer true.
 *
 * The area is watched as well, though AREAID and AREALVL read the item's own
 * area rather than the character's: an item first seen while the client was
 * still moving the character between areas has no room to be found in, and
 * would otherwise keep the nothing that was made of it.
 *
 * Only these are looked at because they are the only ones that can change while
 * a game is being played. Which class is playing, the character flags and the
 * difficulty are fixed for a game, and the filter level is a setting, which
 * already forgets everything when it is changed.
 *
 * Once a frame rather than once an item: reading the world for every item would
 * cost more than the walk this saves. A rule reading an arbitrary character
 * stat through CHARSTAT is not covered, since watching every stat a rule might
 * name would be reading the world constantly to catch a case no rule in the
 * shipped config asks for.
 */
void ForgetVerdictsIfWorldChanged() {
	static DWORD judgedAtLevel = 0;
	static DWORD judgedInArea = 0;

	RefreshForgeRules();

	UnitAny *player = D2CLIENT_GetPlayerUnit();
	if (!player)
		return;

	DWORD level = D2COMMON_GetUnitStat(player, STAT_LEVEL, 0);
	DWORD area = GetPlayerArea();
	if (level == judgedAtLevel && area == judgedInArea)
		return;

	judgedAtLevel = level;
	judgedInArea = area;
	ResetItemVerdicts();
}

std::vector<const Action*> GetItemMapActions(UnitItemInfo *uInfo) {
	World world;
	return VerdictFor(uInfo, world).match.mapActions;
}

RuleMatch GetItemMatch(UnitItemInfo *uInfo) {
	World world;
	return VerdictFor(uInfo, world).match;
}

// What the rules make of an item's name, by what they decided about it.
static string NameBy(UnitItemInfo *uInfo, const string &given, const RuleMatch &match,
		const ItemForge::Verdict &forge, World &world) {
	// Each rule that has a say writes over what the ones before it made of the
	// name, starting from the name the game gave the item.
	string built(given);
	if (forge.claimed) {
		// The Forge hands over one label with every name part already in it, so
		// there is one pass and not one for each rule.
		SubstituteNameVariables(uInfo, built, forge.label);
	} else {
		std::vector<const Action*> actions = MatchingActions(
			filter_rules.For(*uInfo->facts).name, *uInfo->facts, world.Now(), PING_LEVEL_ALL);
		for (unsigned int i = 0; i < actions.size(); i++)
			SubstituteNameVariables(uInfo, built, actions[i]->name);
	}

	// An item a rule would hide is still named while it is in the world, since
	// only a packet can be stopped. Saying so is how a rule set that hides
	// something can be seen to be doing it.
	if (match.blocked)
		built += " [blocked]";
	return built;
}

static string DescriptionBy(UnitItemInfo *uInfo, const ItemForge::Verdict &forge,
		World &world) {
	string built;
	if (forge.claimed) {
		SubstituteNameVariables(uInfo, built, forge.description);
	} else {
		std::vector<const Action*> actions = MatchingActions(
			filter_rules.For(*uInfo->facts).description, *uInfo->facts, world.Now(),
			PING_LEVEL_ALL);
		for (unsigned int i = 0; i < actions.size(); i++)
			SubstituteNameVariables(uInfo, built, actions[i]->description);
	}
	return built;
}

void GetItemName(UnitItemInfo *uInfo, string &name) {
	World world;
	ItemVerdict &verdict = VerdictFor(uInfo, world);
	if (!verdict.named) {
		verdict.given = name;
		verdict.name = NameBy(uInfo, name, verdict.match, verdict.forge, world);
		verdict.named = true;
		// Dear enough that the automap's items must not push it out: there are
		// far more of those than there are names on screen.
		item_verdicts.Protect(uInfo->item->dwUnitId);
	}
	name.assign(verdict.name);
}

std::string GetItemDescription(UnitItemInfo *uInfo) {
	World world;
	ItemVerdict &verdict = VerdictFor(uInfo, world);
	if (!verdict.described) {
		verdict.description = DescriptionBy(uInfo, verdict.forge, world);
		verdict.described = true;
		item_verdicts.Protect(uInfo->item->dwUnitId);
	}
	return verdict.description;
}

void SubstituteNameVariables(UnitItemInfo *uInfo, string &name, const string &action_name) {
	char origName[128], sockets[4], usedsockets[4], code[4], ilvl[4], alvl[4], craft_alvl[4], runename[16] = "", runenum[4] = "0";
	char gemtype[16] = "", gemlevel[16] = "", sellValue[16] = "", statVal[16] = "";
	char lvlreq[4], wpnspd[4], rangeadder[4];

	UnitAny *item = uInfo->item;
	ItemText *txt = D2COMMON_GetItemText(item->dwTxtFileNo);
	char *szCode = txt->szCode;
	code[0] = szCode[0];
	code[1] = szCode[1];
	code[2] = szCode[2];
	code[3] = '\0';
	auto ilvl_int = item->pItemData->dwItemLevel;
	auto alvl_int = GetAffixLevel((BYTE)item->pItemData->dwItemLevel, (BYTE)uInfo->attrs->qualityLevel, uInfo->attrs->magicLevel);
	auto clvl_int = D2COMMON_GetUnitStat(D2CLIENT_GetPlayerUnit(), STAT_LEVEL, 0); 
	sprintf_s(sockets, "%d", D2COMMON_GetUnitStat(item, STAT_SOCKETS, 0));
	sprintf_s(usedsockets, "%d", GetUsedSockets(item));
	sprintf_s(ilvl, "%d", ilvl_int);
	sprintf_s(alvl, "%d", alvl_int);
	sprintf_s(craft_alvl, "%d", GetAffixLevel((BYTE)(ilvl_int/2+clvl_int/2), (BYTE)uInfo->attrs->qualityLevel, uInfo->attrs->magicLevel));
	sprintf_s(origName, "%s", name.c_str());

	sprintf_s(lvlreq, "%d", GetRequiredLevel(uInfo->item));
	sprintf_s(wpnspd, "%d", txt->speed); //Add these as matchable stats too, maybe?
	sprintf_s(rangeadder, "%d", txt->rangeadder);

	UnitAny* pUnit = D2CLIENT_GetPlayerUnit();
	if (pUnit && txt->fQuest == 0) {
		sprintf_s(sellValue, "%d", D2COMMON_GetItemPrice(pUnit, item, D2CLIENT_GetDifficulty(), (DWORD)D2CLIENT_GetQuestInfo(), 0x201, 1));
	}

	if (IsRune(uInfo->attrs)) {
		sprintf_s(runenum, "%d", RuneNumberFromItemCode(code));
		sprintf_s(runename, name.substr(0, name.find(' ')).c_str());
	} else if (IsGem(uInfo->attrs)) {
		sprintf_s(gemlevel, "%s", GetGemLevelString(GetGemLevel(uInfo->attrs)));
		sprintf_s(gemtype, "%s", GetGemTypeString(GetGemType(uInfo->attrs)));
	}

	string baseName = UnicodeToAnsi(D2LANG_GetLocaleText(txt->nLocaleTxtNo));

	ActionReplace replacements[] = {
		{"NAME", origName},
		{"BASENAME", baseName},
		{"SOCKETS", sockets},
		{"USEDSOCKETS", usedsockets},
		{"RUNENUM", runenum},
		{"RUNENAME", runename},
		{"GEMLEVEL", gemlevel},
		{"GEMTYPE", gemtype},
		{"ILVL", ilvl},
		{"ALVL", alvl},
		{"CRAFTALVL", craft_alvl},
		{"LVLREQ", lvlreq},
		{"WPNSPD", wpnspd},
		{"RANGE", rangeadder},
		{"CODE", code},
		{"NL", "\n"},
		{"PRICE", sellValue},
		COLOR_REPLACEMENTS
	};
	name.assign(action_name);
	for (int n = 0; n < sizeof(replacements) / sizeof(replacements[0]); n++) {

		// Revert to non-glide colors here
		if (*p_D2GFX_VideoMode != VIDEO_MODE_GLIDE) {
			if (replacements[n].key == "CORAL") {
				replacements[n].value = "\377c1"; // red
			} else if (replacements[n].key == "SAGE") {
				replacements[n].value = "\377c2"; // green
			} else if (replacements[n].key == "TEAL") {
				replacements[n].value = "\377c3"; // blue
			} else if (replacements[n].key == "LIGHT_GRAY") {
				replacements[n].value = "\377c5"; // gray
			}
		}
		
		while (name.find("%" + replacements[n].key + "%") != string::npos) {
			name.replace(name.find("%" + replacements[n].key + "%"), replacements[n].key.length() + 2, replacements[n].value);
		}
	}

	// stat replacements
	if (name.find("%STAT-") != string::npos) {
		static const std::regex stat_reg("%STAT-([0-9]{1,4})%", std::regex_constants::ECMAScript);
		std::smatch stat_match;

		while (std::regex_search(name, stat_match, stat_reg)) {
			int stat = stoi(stat_match[1].str(), nullptr, 10);
			statVal[0] = '\0';
			if (stat <= (int)STAT_MAX) {
				auto value = D2COMMON_GetUnitStat(item, stat, 0);
				// Hp and mana need adjusting
				if (stat == 7 || stat == 9)
					value /= 256;
				sprintf_s(statVal, "%d", value);
			}
			name.replace(
					stat_match.prefix().length(),
					stat_match[0].length(), statVal);
		}
	}
}


// Returns the (lowest) level requirement (for any class) of an item
BYTE GetRequiredLevel(UnitAny* item) {
	// Some crafted items can supposedly go above 100, but it's practically the same as 100
	BYTE rlvl = 100;

	// The unit for which the required level is calculated
	UnitAny* character = D2CLIENT_GetPlayerUnit();

	// Extra checks for these as they can have charges
	if (item->pItemData->dwQuality == ITEM_QUALITY_RARE || item->pItemData->dwQuality == ITEM_QUALITY_MAGIC) {

		// Save the original class of the character (0-6)
		DWORD temp = character->dwTxtFileNo;

		// Pretend to be every class once, use the lowest req lvl (for charged items)
		for (DWORD i = 0; i < 7; i++) {

			character->dwTxtFileNo = i;
			BYTE temprlvl = (BYTE)D2COMMON_GetItemLevelRequirement(item, character);

			if (temprlvl < rlvl) {

				rlvl = temprlvl;
				//Only one class will have a lower req than the others, so if a lower one is found we can stop
				if (i > 0) { break; }
			}
		}
		// Go back to being original class
		character->dwTxtFileNo = temp;
	} else {
		rlvl = (BYTE)D2COMMON_GetItemLevelRequirement(item, character);
	}

	return rlvl;
}




namespace ItemDisplay {
	bool item_display_initialized = false;

/*
 * The settings a rule may be built against, read once for a whole rule set
 * rather than by each condition that wants them.
 *
 * The maps are held across calls because Config keeps the address it is given
 * and writes through it when settings are saved.
 */
// What reading a rule could not make sense of, said in game.
class FilterDiagnostics : public ItemFilterDiagnostics {
	void IgnoredToken(const std::string &token) override {
		PrintText(1, "Ignored ItemDisplay token: %s", token.c_str());
	}
	void UnreadableValue(const std::string &token) override {
		PrintText(1, "Error processing value for token: %s", token.c_str());
	}
};
static FilterDiagnostics filterDiagnostics;

// The entries switched on, by the number each one is keyed under. A key is
// whatever the file had between the brackets, so one that is not a number names
// nothing and is passed over.
static void ReadGoodSkills(const std::map<std::string, std::string> &list,
		std::vector<unsigned int> &good) {
	for (auto it = list.cbegin(); it != list.cend(); ++it) {
		if (!StringToBool(it->second))
			continue;
		int num = -1;
		std::stringstream ss(it->first);
		if ((ss >> num).fail() || num < 0)
			continue;
		good.push_back(num);
	}
}

static ItemFilterSettings ReadFilterSettings() {
	static std::map<std::string, std::string> classSkills;
	static std::map<std::string, std::string> tabSkills;
	// Emptied first: the maps outlive the file they were read from, so an entry
	// dropped from the filter has to go with it.
	classSkills.clear();
	tabSkills.clear();
	BH::itemConfig->ReadAssoc("ClassSkillsList", classSkills);
	BH::itemConfig->ReadAssoc("TabSkillsList", tabSkills);

	ItemFilterSettings settings;
	// What the tables describe is what a rule is allowed to name.
	settings.statMax = STAT_MAX;
	settings.skillMax = SKILL_MAX;
	settings.bases = std::make_shared<ItemBases>(ItemAttributeMap);
	settings.diagnostics = &filterDiagnostics;
	ReadGoodSkills(classSkills, settings.goodClassSkills);
	ReadGoodSkills(tabSkills, settings.goodTabSkills);
	return settings;
}

	// What the rules were last read against, kept for the Forge's, which are
	// read again each time they are edited.
	static ItemFilterSettings held_settings;

	bool UntestedSettingsUsed() {
		return condition_group.size() > 0;
	}

	ItemForge::Shared& ForgeFilter() {
		return forge_filter;
	}

	static bool drop_sounds_enabled = false;
	static DropSounds::Burst drop_sound_burst;
	static std::atomic<unsigned int> sound_asked_for(0);

	bool& DropSoundsEnabled() {
		return drop_sounds_enabled;
	}

	DropSounds::Burst& DropSoundBurst() {
		return drop_sound_burst;
	}

	void PlaySoundSoon(unsigned int sound) {
		sound_asked_for = sound;
	}

	unsigned int TakeSoundDue(unsigned long nowMs) {
		unsigned int asked = sound_asked_for.exchange(0);
		// Taken either way, so a burst is not left to sound late.
		unsigned int dropped = drop_sound_burst.Take(nowMs);
		return asked ? asked : dropped;
	}

	bool& ForgeEnabled() {
		return forge_enabled;
	}

	std::vector<ItemForge::Problem> ForgeProblems() {
		if (!forge_matcher)
			return std::vector<ItemForge::Problem>();
		return forge_matcher->Problems();
	}

	const ItemFilterSettings& FilterSettings() {
		return held_settings;
	}

	void InitializeItemRules() {
		if (item_display_initialized) return;
		if (!IsInitialized()){
			return;
		}

		item_display_initialized = true;
		rules.clear();
		rule_lines.clear();
		ResetCaches();

		condition_group.clear();
		BH::itemConfig->ReadAssoc("ConditionGroup", condition_group);

		ItemFilterSettings settings = ReadFilterSettings();
		held_settings = settings;
		forge_matcher_stale = true;
		edited_matcher_stale = true;
		forge_readings.Clear();

		filter_rules = RuleIndex(settings.bases);
		BH::itemConfig->ReadMapList("ItemDisplay", rules, &rule_lines);
		for (unsigned int i = 0; i < rules.size(); i++) {
			string buf;
			stringstream ss(rules[i].first);
			vector<string> tokens;
			while (ss >> buf) {
				// check if buf matches any user idendified strings, and replace it if so
				// todo: make config groups nestable?
				// the group token has to be surrounded by whitespace
				// e.g. `the_group && other_group` works but not `(the_group)`
				if (condition_group.count(buf)) {

					string buf2;
					stringstream ssg(condition_group[buf]);

					// enclose group with parens
					tokens.push_back("(");

					while (ssg >> buf2) {
						tokens.push_back(buf2);
					}
					tokens.push_back(")");
				}
				else {
					tokens.push_back(buf);
				}
			}

			LastConditionType = CT_None;
			vector<Condition*> RawConditions;
			for (vector<string>::iterator tok = tokens.begin(); tok < tokens.end(); tok++) {
				Condition::BuildConditions(RawConditions, (*tok), settings);
			}
			Rule *r = new Rule(RawConditions, &(rules[i].second));
			r->action.index = i;

			RuleList.push_back(r);
			filter_rules.File(r);
		}
		cout << "Finished initializing item rules" << endl << endl;
	}

	void UninitializeItemRules() {
		if (item_display_initialized) {
			for (Rule *r : RuleList) {
				for (Condition *condition : r->conditions) {
					delete condition;
				}
				delete r;
			}
		}
		item_display_initialized = false;
		ResetCaches();
		RuleList.clear();
		filter_rules = RuleIndex();
	}
}

static void RefreshForgeRules() {
	// Read with the rules of the filter source and dropped with them: until the
	// game's tables are in there is nothing to read a condition against.
	if (!ItemDisplay::item_display_initialized) {
		edited_matcher.reset();
		if (forge_matcher) {
			ResetItemVerdicts();
			forge_matcher.reset();
		}
		return;
	}

	unsigned int revision = forge_filter.InForceRevision();
	if (forge_matcher && !forge_matcher_stale && revision == forge_matcher_revision)
		return;

	// Before the rules go, since a verdict points into them.
	ResetItemVerdicts();
	forge_matcher.reset(new ItemForge::Matcher(forge_filter.InForce(),
		ItemDisplay::held_settings, &forge_readings));
	forge_matcher_revision = revision;
	forge_matcher_stale = false;
}

// What the Forge's previews are judged by: the filter as it is being edited, which
// while none of its rules are unsaved is the one in force. NULL before the rules
// are read.
// Nothing it gives out is kept past the judging, so it can be made again at any
// time.
static ItemForge::Matcher* EditedMatcher() {
	RefreshForgeRules();
	if (!forge_matcher || !forge_filter.RulesChanged()) {
		edited_matcher.reset();
		return forge_matcher.get();
	}

	unsigned int revision = forge_filter.RulesRevision();
	if (!edited_matcher || edited_matcher_stale || revision != edited_matcher_revision) {
		edited_matcher.reset(new ItemForge::Matcher(forge_filter.Get(),
			ItemDisplay::held_settings, &forge_readings));
		edited_matcher_revision = revision;
		edited_matcher_stale = false;
	}
	return edited_matcher.get();
}

static RuleMatch MatchBy(ItemForge::Matcher *matcher, const ItemFacts &facts,
		const FilterContext &context, unsigned int pingLevel, ItemForge::Verdict *forge) {
	if (forge)
		*forge = ItemForge::Verdict();

	if (forge_enabled && matcher && ItemDisplay::item_display_initialized) {
		RuleMatch match;
		ItemForge::Verdict verdict;
		if (matcher->Judge(facts, context, pingLevel, match, verdict)) {
			if (forge)
				*forge = verdict;
			return match;
		}
	}

	return MatchRules(filter_rules.For(facts).Deciding(), facts, context, pingLevel);
}

RuleMatch MatchItem(const ItemFacts &facts, const FilterContext &context,
		unsigned int pingLevel, ItemForge::Verdict *forge) {
	return MatchBy(forge_matcher.get(), facts, context, pingLevel, forge);
}

// Says which line of the filter source a rule was read from, as the file has it.
static void TraceLine(ItemTrace &trace, unsigned int index) {
	if (index >= rules.size())
		return;
	trace.lineNumber = rule_lines[index];
	trace.line = "ItemDisplay[" + rules[index].first + "]: " + rules[index].second;
}

// What both filters decided, bar what the item comes to be called, which
// depends on whether there is an item to ask.
static ItemTrace TraceVerdict(const ItemFacts &facts, const FilterContext &context,
		const RuleMatch &match, const ItemForge::Verdict &forge) {
	ItemTrace trace;
	trace.judged = true;
	trace.code.assign(facts.code, facts.code[0] ? 3 : 0);
	trace.color = ItemSample::GroundColor(facts);
	trace.hidden = match.blocked;
	if (!match.blocked) {
		const unsigned int pingLevel = Item::GetPingLevel();
		trace.marker = ItemForge::MarkerFor(match.mapActions, pingLevel);
		for (const Action *action : match.mapActions)
			if (action->pingLevel > pingLevel &&
					ItemForge::MarkerFor({ action }, action->pingLevel).Draws() &&
					(trace.markedFrom == 0 || action->pingLevel < trace.markedFrom))
				trace.markedFrom = action->pingLevel;
	}
	trace.forge = forge.claimed;
	if (forge.claimed) {
		trace.group = forge.group;
		trace.rule = forge.rule;
		trace.nameParts = forge.nameParts;
		return trace;
	}

	trace.file = WholeFile::NameOf(BH::itemConfig->GetConfigName());
	if (match.blocked) {
		TraceLine(trace, match.ignoreIndex);
	} else {
		std::vector<const Action*> named = MatchingActions(filter_rules.For(facts).name,
			facts, context, PING_LEVEL_ALL);
		if (!named.empty())
			TraceLine(trace, named.back()->index);
	}
	return trace;
}

ItemTrace TraceSample(const ItemFacts &facts, const FilterContext &context,
		const std::map<std::string, std::string> &values) {
	ItemForge::Verdict forge;
	RuleMatch match = MatchBy(EditedMatcher(), facts, context, Item::GetPingLevel(), &forge);
	ItemTrace trace = TraceVerdict(facts, context, match, forge);

	std::map<std::string, std::string> filled = values;
	trace.item = filled["NAME"];
	if (forge.claimed) {
		trace.label = ItemSample::Fill(forge.label, filled);
		filled["NAME"] = "";
		trace.description = ItemSample::Fill(forge.description, filled);
		return trace;
	}

	// Each line that has a say writes over what the ones before it made of the
	// name, as it does for an item in the world.
	const FiledRules &filed = filter_rules.For(facts);
	std::string built = trace.item;
	for (const Action *action : MatchingActions(filed.name, facts, context, PING_LEVEL_ALL)) {
		filled["NAME"] = built;
		built = ItemSample::Fill(action->name, filled);
	}
	trace.label = built;
	built.clear();
	for (const Action *action : MatchingActions(filed.description, facts, context,
			PING_LEVEL_ALL)) {
		filled["NAME"] = built;
		built = ItemSample::Fill(action->description, filled);
	}
	trace.description = built;
	return trace;
}

FilterContext SampleContext(const ItemSample::Sample &sample) {
	FilterContext context = sample.Context();
	context.filterLevel = Item::GetFilterLevel();
	if (D2CLIENT_GetPlayerUnit() && *p_D2LAUNCH_BnData)
		context.charFlags = (*p_D2LAUNCH_BnData)->nCharFlags;
	return context;
}

static std::vector<HideGuard::Judged> JudgeProbes(const std::vector<HideGuard::Probe> &probes,
		ItemForge::Matcher *matcher) {
	const unsigned int pingLevel = Item::GetPingLevel();
	std::vector<HideGuard::Judged> judged;
	judged.reserve(probes.size());
	for (const HideGuard::Probe &probe : probes) {
		const ItemFacts &facts = probe.sample->Facts();
		const FilterContext context = SampleContext(*probe.sample);
		RuleMatch match;
		ItemForge::Verdict verdict;
		if (matcher->Judge(facts, context, pingLevel, match, verdict))
			judged.push_back(HideGuard::Judged(match.blocked, true, verdict.group, verdict.rule));
		else
			judged.push_back(HideGuard::Judged(MatchRules(filter_rules.For(facts).Deciding(),
				facts, context, pingLevel).blocked, false, 0, 0));
	}
	return judged;
}

// The probes, and what the filter in force and the one being edited make of them,
// each worked out again only once something it was worked out from has changed.
namespace {
struct ProbesJudged {
	std::vector<HideGuard::Probe> probes;
	size_t bases;					// how many the tables held as the probes were made
	std::vector<HideGuard::Judged> before, after;
	unsigned int generation, revision;

	ProbesJudged() : bases(0), generation(0), revision(0) {}
};
}  // namespace

// NULL while there is nothing unsaved that an item is judged by, or nothing to
// judge by.
static const ProbesJudged *JudgeSaving() {
	static ProbesJudged held;
	ItemForge::Matcher *edited = EditedMatcher();
	if (!edited || edited == forge_matcher.get() || !Catalogue::Loaded())
		return NULL;

	bool afresh = held.probes.empty();
	if (held.bases != ItemAttributeMap.size()) {
		held.probes = HideGuard::Probes(ItemAttributeMap, UniqueCatalogue::Sources(),
			SetCatalogue::Pieces());
		held.bases = ItemAttributeMap.size();
		afresh = true;
	}
	// The generation moves on with the filter in force and the levels set.
	afresh = afresh || held.generation != verdicts_generation;
	if (afresh)
		held.before = JudgeProbes(held.probes, forge_matcher.get());
	if (afresh || held.revision != forge_filter.RulesRevision())
		held.after = JudgeProbes(held.probes, edited);
	held.generation = verdicts_generation;
	held.revision = forge_filter.RulesRevision();
	return &held;
}

HideGuard::Losses LossesOnSaving() {
	const ProbesJudged *judged = JudgeSaving();
	return judged ? HideGuard::Weigh(judged->probes, judged->before, judged->after) :
		HideGuard::Losses();
}

HideGuard::Losses LossesOnSaving(unsigned int group, unsigned int rule) {
	const ProbesJudged *judged = JudgeSaving();
	return judged ? HideGuard::WeighRule(judged->probes, judged->before, judged->after,
		group, rule) : HideGuard::Losses();
}

ItemTrace TraceItem(UnitItemInfo *uInfo) {
	// Named by the game first, which comes back in through the rules above and
	// so says what the game itself calls the item.
	GetItemName(uInfo->item);
	World world;
	std::string given;
	{
		ItemVerdict &verdict = VerdictFor(uInfo, world);
		given = verdict.named ? verdict.given : std::string(uInfo->attrs->name);
	}

	// Named from here on without the game: the rules it would name the item by
	// are not these while the Forge's filter has unsaved changes.
	ItemForge::Verdict forge;
	RuleMatch match = MatchBy(EditedMatcher(), *uInfo->facts, world.Now(),
		Item::GetPingLevel(), &forge);
	ItemTrace trace = TraceVerdict(*uInfo->facts, world.Now(), match, forge);
	trace.item = uInfo->attrs->name;
	trace.label = NameBy(uInfo, given, match, forge, world);
	trace.description = DescriptionBy(uInfo, forge, world);
	return trace;
}

static ItemTrace pointed_at;
static DWORD pointed_id = 0, pointed_flags = 0;
static unsigned int pointed_generation = 0, pointed_revision = 0;

void NoteItemPointedAt(UnitItemInfo *uInfo) {
	// The pointer rests on one item for many frames, and nothing about it
	// changes while the rules and the item are what they were.
	DWORD id = uInfo->item->dwUnitId;
	DWORD flags = uInfo->item->pItemData->dwFlags;
	if (pointed_at.judged && id == pointed_id && flags == pointed_flags &&
			pointed_generation == verdicts_generation &&
			pointed_revision == forge_filter.RulesRevision())
		return;
	pointed_at = TraceItem(uInfo);
	pointed_id = id;
	pointed_flags = flags;
	pointed_generation = verdicts_generation;
	pointed_revision = forge_filter.RulesRevision();
}

ItemTrace LastItemPointedAt() {
	// Judged again once the rules have changed, where the item is still there to
	// be judged.
	if (!pointed_at.judged || (pointed_generation == verdicts_generation &&
			pointed_revision == forge_filter.RulesRevision()))
		return pointed_at;
	pointed_generation = verdicts_generation;
	pointed_revision = forge_filter.RulesRevision();
	if (!D2CLIENT_GetPlayerUnit())
		return pointed_at;
	UnitAny *item = D2CLIENT_FindServerSideUnit(pointed_id, UNIT_ITEM);
	if (!item || !item->pItemData || item->pItemData->dwFlags != pointed_flags)
		return pointed_at;
	LiveItem live(item);
	if (live.Known())
		pointed_at = TraceItem(&live.Unit());
	return pointed_at;
}

void HandleUnknownItemCode(char *code, char *tag) {
	// If the MPQ files arent loaded yet then this is expected
	if (!IsInitialized()){
		return;
	}

	// Avoid spamming endlessly
	if (UnknownItemCodes.size() > 10 || (*BH::MiscToggles2)["Allow Unknown Items"].state) {
		return;
	}
	if (UnknownItemCodes.find(code) == UnknownItemCodes.end()) {
		PrintText(1, "Unknown item code %s: %c%c%c\n", tag, code[0], code[1], code[2]);
		UnknownItemCodes[code] = 1;
	}
}
