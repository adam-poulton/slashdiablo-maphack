#include "MadeItem.h"
#include <algorithm>
#include <sstream>
#include "ConditionStats.h"
#include "../../Constants.h"
#include "../../StringUtil.h"

namespace MadeItem {
	namespace {
		struct QualityRow {
			const char* label;
			unsigned int asked, make;		// of a condition
		};

		const QualityRow Qualities[QualityCount] = {
			{ "Inferior", ConditionRows::NonMagic, ConditionRows::Inferior },
			{ "Normal", ConditionRows::NonMagic, ConditionRows::AnyMake },
			{ "Superior", ConditionRows::NonMagic, ConditionRows::Superior },
			{ "Magic", ConditionRows::Magic, ConditionRows::AnyMake },
			{ "Rare", ConditionRows::Rare, ConditionRows::AnyMake },
			{ "Set", ConditionRows::Set, ConditionRows::AnyMake },
			{ "Unique", ConditionRows::Unique, ConditionRows::AnyMake },
			{ "Crafted", ConditionRows::Crafted, ConditionRows::AnyMake },
		};

		unsigned int QualityOf(const ItemFacts& facts) {
			switch (facts.quality) {
			case ITEM_QUALITY_INFERIOR: return Inferior;
			case ITEM_QUALITY_SUPERIOR: return Superior;
			case ITEM_QUALITY_MAGIC: return Magic;
			case ITEM_QUALITY_RARE: return Rare;
			case ITEM_QUALITY_SET: return Set;
			case ITEM_QUALITY_UNIQUE: return Unique;
			case ITEM_QUALITY_CRAFT: return Crafted;
			default: return Normal;
			}
		}

		// The kinds of item that are magic at the least: rings, amulets, jewels and
		// charms, by their ItemTypes.txt codes.
		const char* const Magical[] = { "ring", "amul", "jewl", "scha", "mcha", "lcha" };

		// How well a name fits what is typed, the best first: it is the name, its first
		// words, or how those begin.
		enum Fit { IsName, FirstWords, NameStarts, WordStarts, Holds, NoFit };

		Fit FitOf(const Choice& choice, const std::string& typed, const std::vector<std::string>& words) {
			for (const std::string& word : words)
				if (choice.search.find(word) == std::string::npos)
					return NoFit;
			if (choice.search.compare(0, typed.size(), typed) == 0)
				return typed.size() == choice.name.size() ? IsName :
					choice.search[typed.size()] == ' ' ? FirstWords : NameStarts;
			const size_t at = (" " + choice.search.substr(0, choice.name.size())).find(" " + typed);
			return at != std::string::npos ? WordStarts : Holds;
		}
	}

	const char* QualityLabel(unsigned int quality) {
		return Qualities[quality < QualityCount ? quality : Normal].label;
	}

	Fields Read(const ConditionRows::Rows& item, const ItemSample::Lookup& lookup) {
		const ItemSample::Sample sample(item, lookup);
		const ItemFacts& facts = sample.Facts();
		Fields fields;
		if (sample.Known())
			fields.code.assign(facts.code, 3);
		fields.quality = QualityOf(facts);
		fields.sockets = facts.sockets;
		fields.level = facts.level;
		fields.ethereal = facts.ethereal;
		fields.identified = facts.identified;
		fields.runeword = facts.runeword;
		return fields;
	}

	void Write(ConditionRows::Rows& item, const Fields& was, const Fields& now) {
		using namespace ConditionRows;
		if (now.code != was.code) {
			item.items = now.code;
			// Each of these names an item as well.
			item.minRune = item.maxRune = item.minGem = item.maxGem = NoBound;
			item.gemType = 0;
			item.grades = 0;
		}
		if (now.quality != was.quality && now.quality < QualityCount) {
			item.quality = Qualities[now.quality].asked;
			item.make = Qualities[now.quality].make;
		}
		if (now.sockets != was.sockets)
			item.minSockets = item.maxSockets = now.sockets > 0 ? (int)now.sockets : NoBound;
		if (now.level != was.level)
			item.minLevel = item.maxLevel = now.level != ItemSample::DefaultLevel ?
				(int)now.level : NoBound;
		if (now.ethereal != was.ethereal)
			item.ethereal = now.ethereal ? IsEthereal : EitherWay;
		// Unless it is said, a plain item is identified and any other is not, as each
		// drops. One that turns from either into the other is as that drops.
		const bool plain = now.quality <= MadeItem::Superior;
		if (plain != (was.quality <= MadeItem::Superior))
			item.identified = Either;
		else if (now.identified != was.identified)
			item.identified = now.identified == plain ? Either : now.identified ? Yes : No;
		if (now.runeword != was.runeword)
			item.runeword = now.runeword ? Yes : Either;
	}

	std::vector<ConditionRows::StatRow> StatsOf(const ConditionRows::Rows& item) {
		std::vector<ConditionRows::StatRow> has;
		for (const ConditionRows::StatRow& row : item.stats) {
			unsigned int kind = 0;
			int param = 0;
			const bool sum = row.what.find('+') != std::string::npos;
			const bool named = ConditionStats::Split(row.what, kind, param);
			if (row.orPrevious || row.op == '<' || sum ||
					(named && !ConditionStats::Kinds()[kind].carried))
				continue;
			has.push_back(ConditionRows::StatRow(row.what, '=', row.value + (row.op == '>' ? 1 : 0)));
		}
		return has;
	}

	Limits LimitsOf(const ItemDescription::Base* base) {
		Limits limits;
		if (!base)
			return limits;
		const bool magical = std::find(std::begin(Magical), std::end(Magical), base->type) !=
			std::end(Magical);
		limits.ethereal = base->weapon || base->defense.Any();
		limits.qualities = limits.ethereal || magical;
		limits.plainest = magical ? Magic : limits.ethereal ? Inferior : Normal;
		limits.sockets = (unsigned int)(std::max)(0, base->maxSockets);
		return limits;
	}

	Fields Within(const Fields& fields, const Limits& limits) {
		Fields within = fields;
		if (!limits.qualities) {
			within.quality = Normal;
		}
		within.ethereal = fields.ethereal && limits.ethereal;
		within.runeword = fields.runeword && limits.sockets > 0;
		within.sockets = (std::min)(fields.sockets, limits.sockets);
		return within;
	}

	Choice::Choice(const std::string& name, const std::string& said, const std::string& code,
			unsigned int quality, unsigned int level) :
			name(name), said(said), code(code), quality(quality), level(level),
			search(ToLower(name + " " + said)) {}

	std::vector<const Choice*> Find(const std::vector<Choice>& choices, const std::string& typed,
			size_t most) {
		std::vector<std::string> words;
		std::string joined, word;
		std::stringstream stream(ToLower(typed));
		while (stream >> word) {
			joined += (joined.empty() ? "" : " ") + word;
			words.push_back(word);
		}
		std::vector<const Choice*> fits[NoFit], found;
		if (words.empty())
			return found;
		for (const Choice& choice : choices) {
			const Fit fit = FitOf(choice, joined, words);
			if (fit != NoFit)
				fits[fit].push_back(&choice);
		}
		for (const std::vector<const Choice*>& each : fits)
			found.insert(found.end(), each.begin(), each.end());
		if (found.size() > most)
			found.resize(most);
		return found;
	}

	Fields Picked(const Fields& fields, const Choice& choice, const Limits& limits) {
		Fields picked = fields;
		picked.code = choice.code;
		if (!choice.IsBase()) {
			picked.quality = choice.quality;
			picked.identified = false;
			picked.runeword = false;
			picked.sockets = 0;
			picked.level = (std::max)(choice.level, ItemSample::DefaultLevel);
		} else if (fields.quality == Set || fields.quality == Unique) {
			picked.quality = Normal;
			picked.level = ItemSample::DefaultLevel;
		}
		picked.quality = (std::max)(picked.quality, limits.plainest);
		return Within(picked, limits);
	}
}
