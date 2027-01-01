#include "ItemSample.h"
#include <algorithm>
#include <sstream>
#include "ItemFilter.h"
#include "../../ItemDescription.h"
#include "../../ItemRarity.h"

namespace ItemSample {
	namespace {
		const char* const UnknownName = "Item";

		const unsigned int DefaultCharLevel = 90;

		// The codes of each type of gem as GEMTYPE numbers them from 1, a letter
		// of each code for each grade from chipped to perfect.
		struct GemCodes {
			const char* first;
			const char* second;
			const char* third;
		};

		const GemCodes Gems[ConditionRows::GemTypes] = {
			{ "ggggg", "cfszp", "vvvvv" },
			{ "ggggg", "cfslp", "wwwww" },
			{ "ggggg", "cfslp", "ggggg" },
			{ "ggggg", "cfslp", "rrrrr" },
			{ "ggggg", "cfslp", "bbbbb" },
			{ "ggggg", "cfslp", "yyyyy" },
			{ "sssss", "kkkkk", "cfulz" },
		};

		// The quality the item is, for each the rows can ask for.
		const unsigned int Qualities[ConditionRows::QualityCount] = {
			ITEM_QUALITY_NORMAL,	// any
			ITEM_QUALITY_NORMAL,
			ITEM_QUALITY_MAGIC,
			ITEM_QUALITY_RARE,
			ITEM_QUALITY_SET,
			ITEM_QUALITY_UNIQUE,
			ITEM_QUALITY_CRAFT,
		};

		// A whole number the item has to have that lies within the bounds asked.
		unsigned int Within(int min, int max, unsigned int otherwise) {
			if (min != ConditionRows::NoBound)
				return (unsigned int)min;
			if (max != ConditionRows::NoBound && (unsigned int)max < otherwise)
				return (unsigned int)max;
			return otherwise;
		}

		// The code of the rune or the gem the rows ask for by its number, or
		// nothing where they ask for neither.
		std::string NumberedCode(const ConditionRows::Rows& rows) {
			using ConditionRows::NoBound;
			if (rows.minRune != NoBound || rows.maxRune != NoBound) {
				unsigned int rune = Within(rows.minRune, rows.maxRune, ConditionRows::Runes);
				if (rune < 1 || rune > ConditionRows::Runes)
					return std::string();
				return (rune < 10 ? "r0" : "r") + std::to_string(rune);
			}
			if (rows.minGem == NoBound && rows.maxGem == NoBound && rows.gemType == 0)
				return std::string();
			unsigned int grade = Within(rows.minGem, rows.maxGem, ConditionRows::GemGrades);
			unsigned int type = rows.gemType ? rows.gemType : 1;
			if (grade < 1 || grade > ConditionRows::GemGrades || type > ConditionRows::GemTypes)
				return std::string();
			const GemCodes& codes = Gems[type - 1];
			return { codes.first[grade - 1], codes.second[grade - 1], codes.third[grade - 1] };
		}

		// The stats the filter reads a word as where it stands for more than one, or
		// for one or another by the kind of item it is on.
		std::vector<unsigned short> StatsOf(const std::string& word, const ItemAttributes& attrs) {
			if (word == "RES")
				return { STAT_FIRERESIST, STAT_COLDRESIST, STAT_LIGHTNINGRESIST, STAT_POISONRESIST };
			if (word == "ED" && (attrs.flags & ITEM_GROUP_ALLARMOR))
				return { STAT_ENHANCEDDEFENSE };
			if (word == "ED")
				return { STAT_ENHANCEDMAXIMUMDAMAGE, STAT_ENHANCEDMINIMUMDAMAGE };
			if (word == "MAXDUR")
				return { STAT_ENHANCEDMAXDURABILITY };
			return std::vector<unsigned short>();
		}

		// The stats the rows ask for, as the filter reads them, each as large as
		// it has to be. What is asked of something that is not a stat, such as a
		// price, or of a sum of several is left out, as is all but the first of
		// several alternatives.
		void AddStats(const std::vector<ConditionRows::StatRow>& asked,
				const ItemAttributes& attrs, std::vector<StatEntry>& entries) {
			ItemFilterSettings settings;
			settings.statMax = settings.skillMax = 0xFFFF;
			for (const ConditionRows::StatRow& row : asked) {
				if (row.orPrevious || row.op == '<')
					continue;
				const int least = row.value + (row.op == '>' ? 1 : 0);
				for (unsigned short stat : StatsOf(row.what, attrs))
					entries.push_back({ stat, 0, least });
				std::vector<Condition*> read;
				LastConditionType = CT_None;
				std::string text = row.what + row.op + std::to_string(row.value);
				Condition::BuildConditions(read, text, settings);
				for (Condition* condition : read) {
					const ItemStatCondition* stat = dynamic_cast<ItemStatCondition*>(condition);
					if (stat)
						entries.push_back({ (unsigned short)stat->Stat(),
							(unsigned short)stat->Sub(),
							(int)stat->Target() + (row.op == '>' ? 1 : 0) });
					delete condition;
				}
			}
		}

		void ReplaceAll(std::string& text, const std::string& from, const std::string& to) {
			size_t at = 0;
			while ((at = text.find(from, at)) != std::string::npos) {
				text.replace(at, from.length(), to);
				at += to.length();
			}
		}
	}

	int Sample::Held::Stat(unsigned int stat, unsigned int sub) const {
		for (const StatEntry& entry : entries)
			if (entry.stat == stat && entry.sub == sub)
				return entry.value;
		return 0;
	}

	Sample::Sample(const ConditionRows::Rows& rows, const Lookup& lookup) :
			blank(), facts(), world(), name(UnknownName), known(false) {
		facts.attrs = &blank;
		// The first word that is a code the tables hold. A word for a kind of
		// item names no one item to show.
		std::stringstream words(rows.items);
		std::string word;
		while (!known && words >> word)
			Become(word, lookup);
		if (!known)
			Become(NumberedCode(rows), lookup);

		facts.stats = &stats;
		facts.name = name;
		facts.ground = true;
		facts.quality = Qualities[rows.quality < ConditionRows::QualityCount ?
			rows.quality : ConditionRows::AnyQuality];
		const bool plain = facts.quality == ITEM_QUALITY_NORMAL;
		if (plain && rows.make == ConditionRows::Superior)
			facts.quality = ITEM_QUALITY_SUPERIOR;
		else if (plain && rows.make == ConditionRows::Inferior)
			facts.quality = ITEM_QUALITY_INFERIOR;
		// A plain item has nothing to identify, and the game has it identified as
		// it drops.
		facts.identified = rows.identified == ConditionRows::Yes ||
			(rows.identified != ConditionRows::No && plain);
		facts.runeword = rows.runeword == ConditionRows::Yes;
		facts.ethereal = rows.ethereal == ConditionRows::IsEthereal;
		facts.level = (unsigned char)(std::min)(Within(rows.minLevel, rows.maxLevel,
			DefaultLevel), 99u);

		unsigned int sockets = Within(rows.minSockets, rows.maxSockets, 0);
		facts.sockets = (unsigned char)(std::min)(sockets, 6u);
		facts.hasSockets = facts.sockets > 0;
		if (facts.sockets > 0)
			stats.entries.push_back({ STAT_SOCKETS, 0, facts.sockets });
		AddStats(rows.stats, *facts.attrs, stats.entries);

		world.charFlags = rows.gameType == ConditionRows::Classic ? 0 : PLAYER_TYPE_EXPANSION;
		world.difficulty = (rows.difficulty ? rows.difficulty : ConditionRows::Difficulties) - 1;
		world.charLevel = Within(rows.minChar, rows.maxChar, DefaultCharLevel);
		if (rows.charClass >= 1 && rows.charClass <= ConditionRows::CharClasses)
			world.charClass = rows.charClass - 1;
		characterStats.entries.push_back({ STAT_LEVEL, 0, (int)world.charLevel });
	}

	void Sample::Become(const std::string& code, const Lookup& lookup) {
		ItemAttributes* found = lookup && code.length() == 3 ? lookup(code) : NULL;
		if (!found)
			return;
		facts.attrs = found;
		// Named as the game names it, from the string table. The tables' own names
		// are not always that: Misc.txt has "ring" and "Charm Small".
		const std::string named = ItemDescription::BaseName(code);
		name = named != code ? named : found->name;
		std::copy(code.begin(), code.end(), facts.code);
		known = true;
	}

	// The character's stats are pointed at here, since they are this sample's
	// own.
	FilterContext Sample::Context() const {
		FilterContext context = world;
		context.charStats = &characterStats;
		return context;
	}

	std::map<std::string, std::string> Sample::Values() const {
		std::map<std::string, std::string> values;
		std::string code(facts.code, facts.code[0] ? 3 : 0);
		std::string level = std::to_string((unsigned int)facts.level);

		values["NAME"] = name;
		values["BASENAME"] = name;
		values["CODE"] = code;
		values["SOCKETS"] = std::to_string((unsigned int)facts.sockets);
		values["USEDSOCKETS"] = "0";
		values["ILVL"] = level;
		values["ALVL"] = std::to_string((unsigned int)GetAffixLevel(facts.level,
			facts.attrs->qualityLevel, facts.attrs->magicLevel));
		values["CRAFTALVL"] = values["ALVL"];
		values["LVLREQ"] = "1";
		values["WPNSPD"] = "0";
		values["RANGE"] = "0";
		values["PRICE"] = "0";
		values["NL"] = "\n";

		bool rune = known && IsRune(facts.attrs);
		values["RUNENUM"] = rune ?
			std::to_string((unsigned int)RuneNumberFromItemCode(const_cast<char*>(facts.code))) : "0";
		values["RUNENAME"] = rune ? name.substr(0, name.find(' ')) : "";
		bool gem = known && IsGem(facts.attrs);
		values["GEMLEVEL"] = gem ? GetGemLevelString(GetGemLevel(facts.attrs)) : "";
		values["GEMTYPE"] = gem ? GetGemTypeString(GetGemType(facts.attrs)) : "";
		return values;
	}

	std::string Fill(const std::string& text, const std::map<std::string, std::string>& values) {
		std::string filled = text;
		// The name first, as it may bring tokens of its own with it.
		std::map<std::string, std::string>::const_iterator named = values.find("NAME");
		if (named != values.end())
			ReplaceAll(filled, "%NAME%", named->second);
		for (const std::pair<const std::string, std::string>& value : values)
			ReplaceAll(filled, "%" + value.first + "%", value.second);

		ActionReplace colors[] = { COLOR_REPLACEMENTS };
		for (const ActionReplace& color : colors)
			ReplaceAll(filled, "%" + color.key + "%", color.value);
		return filled;
	}

	TextColor GroundColor(const ItemFacts& facts) {
		if (facts.quality <= ITEM_QUALITY_SUPERIOR && (facts.ethereal || facts.sockets > 0))
			return Grey;
		return RarityColor(RarityFromQuality(facts.quality));
	}

	Shown Show(const ItemForge::Filter& filter, const ItemForge::Rule& rule,
			const Sample& sample, const ItemFilterSettings& settings) {
		ItemForge::Filter one;
		one.tiers = filter.tiers;
		one.nameParts = filter.nameParts;
		ItemForge::Group group;
		group.rules.push_back(rule);
		group.rules[0].condition.clear();
		one.groups.push_back(group);

		ItemForge::Compiled compiled(one, settings);
		return Show(compiled, 0, 0, sample);
	}

	Shown Show(ItemForge::Compiled& filter, unsigned int group, unsigned int rule,
			const Sample& sample) {
		ItemForge::Verdict verdict = filter.ClaimedBy(group, rule, sample.Facts(), sample.Context());

		std::map<std::string, std::string> values = sample.Values();
		Shown shown;
		shown.label = Fill(verdict.label, values);
		shown.color = GroundColor(sample.Facts());
		// A description starts from nothing, as the game builds one.
		values["NAME"] = "";
		shown.description = Fill(verdict.description, values);
		shown.look = verdict.look;
		return shown;
	}
}
