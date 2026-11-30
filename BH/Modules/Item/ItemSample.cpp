#include "ItemSample.h"
#include <algorithm>
#include <sstream>
#include "ItemFilter.h"

namespace ItemSample {
	namespace {
		const char* const UnknownName = "Item";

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
			attrs(), facts(), name(UnknownName), known(false) {
		// The first word that is a code the tables hold. A word for a kind of
		// item names no one item to show.
		std::stringstream words(rows.items);
		std::string word;
		while (!known && words >> word) {
			if (word.length() != 3)
				continue;
			ItemAttributes* found = lookup ? lookup(word) : NULL;
			if (!found)
				continue;
			attrs = *found;
			name = attrs.name;
			facts.code[0] = word[0];
			facts.code[1] = word[1];
			facts.code[2] = word[2];
			known = true;
		}

		facts.attrs = &attrs;
		facts.stats = &stats;
		facts.name = name;
		facts.identified = true;
		facts.ground = true;
		facts.quality = Qualities[rows.quality < ConditionRows::QualityCount ?
			rows.quality : ConditionRows::AnyQuality];
		facts.ethereal = rows.ethereal == ConditionRows::IsEthereal;
		facts.level = (unsigned char)(std::min)(Within(rows.minLevel, rows.maxLevel,
			DefaultLevel), 99u);

		unsigned int sockets = Within(rows.minSockets, rows.maxSockets, 0);
		facts.sockets = (unsigned char)(std::min)(sockets, 6u);
		facts.hasSockets = facts.sockets > 0;
		if (facts.sockets > 0)
			stats.entries.push_back({ STAT_SOCKETS, 0, facts.sockets });
	}

	FilterContext Sample::Context() const {
		FilterContext context = {};
		context.charLevel = 90;
		context.difficulty = 2;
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
			attrs.qualityLevel, attrs.magicLevel));
		values["CRAFTALVL"] = values["ALVL"];
		values["LVLREQ"] = "1";
		values["WPNSPD"] = "0";
		values["RANGE"] = "0";
		values["PRICE"] = "0";
		values["NL"] = "\n";

		ItemAttributes* held = const_cast<ItemAttributes*>(&attrs);
		bool rune = known && IsRune(held);
		values["RUNENUM"] = rune ?
			std::to_string((unsigned int)RuneNumberFromItemCode(const_cast<char*>(facts.code))) : "0";
		values["RUNENAME"] = rune ? name.substr(0, name.find(' ')) : "";
		bool gem = known && IsGem(held);
		values["GEMLEVEL"] = gem ? GetGemLevelString(GetGemLevel(held)) : "";
		values["GEMTYPE"] = gem ? GetGemTypeString(GetGemType(held)) : "";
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

	Shown Show(const ItemForge::Filter& filter, const ItemForge::Rule& rule,
			const Sample& sample, const ItemFilterSettings& settings) {
		ItemForge::Filter one;
		one.tiers = filter.tiers;
		one.nameParts = filter.nameParts;
		ItemForge::Group group;
		group.rules.push_back(rule);
		group.rules[0].condition.clear();
		group.rules[0].enabled = true;
		one.groups.push_back(group);

		ItemForge::Compiled compiled(one, settings);
		ItemForge::Verdict verdict = compiled.Judge(sample.Facts(), sample.Context());

		std::map<std::string, std::string> values = sample.Values();
		Shown shown;
		shown.label = Fill(verdict.label, values);
		// A description starts from nothing, as the game builds one.
		values["NAME"] = "";
		shown.description = Fill(verdict.description, values);
		shown.look = verdict.look;
		return shown;
	}
}
