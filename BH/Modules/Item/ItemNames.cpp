#include "ItemNames.h"
#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>
#include "ConditionRows.h"

namespace ItemNames {
	namespace {
		std::string Lower(std::string text) {
			std::transform(text.begin(), text.end(), text.begin(),
				[](unsigned char c) { return (char)std::tolower(c); });
			return text;
		}

		// The game's tables write a few names without a capital.
		std::string Capitalised(std::string text) {
			if (!text.empty())
				text[0] = (char)std::toupper((unsigned char)text[0]);
			return text;
		}

		Entry Make(const std::string& word, const std::string& name, bool kind) {
			Entry entry;
			entry.word = word;
			entry.name = name;
			// The word as well, so someone who does know a code can type it.
			entry.search = Lower(name + " " + word);
			entry.kind = kind;
			return entry;
		}
	}

	std::vector<Entry> Build(const std::vector<std::pair<std::string, std::string>>& items) {
		std::vector<Entry> entries;
		for (const ConditionRows::ItemKind& kind : ConditionRows::ItemKinds())
			entries.push_back(Make(kind.word, kind.label, true));

		std::map<std::string, unsigned int> named;
		for (const std::pair<std::string, std::string>& item : items)
			named[Lower(item.second)]++;

		std::vector<Entry> ones;
		for (const std::pair<std::string, std::string>& item : items) {
			if (item.first.length() != 3 || item.second.empty())
				continue;
			std::string name = Capitalised(item.second);
			if (named[Lower(item.second)] > 1)
				name += " (" + item.first + ")";
			ones.push_back(Make(item.first, name, false));
		}
		std::sort(ones.begin(), ones.end(), [](const Entry& a, const Entry& b) {
			return a.search < b.search;
		});
		entries.insert(entries.end(), ones.begin(), ones.end());
		return entries;
	}

	std::string NameOf(const std::vector<Entry>& entries, const std::string& word) {
		for (const Entry& entry : entries)
			if (entry.word == word)
				return entry.name;
		return word;
	}

	std::vector<std::string> Words(const std::string& items) {
		std::vector<std::string> words;
		std::stringstream stream(items);
		std::string word;
		while (stream >> word)
			if (std::find(words.begin(), words.end(), word) == words.end())
				words.push_back(word);
		return words;
	}

	std::string Joined(const std::vector<std::string>& words) {
		std::string items;
		for (const std::string& word : words)
			items += (items.empty() ? "" : " ") + word;
		return items;
	}

	std::string Summary(const std::vector<Entry>& entries,
			const std::vector<std::string>& words, size_t most) {
		std::string summary;
		for (size_t shown = words.size(); shown > 0; shown--) {
			summary.clear();
			for (size_t i = 0; i < shown; i++)
				summary += (i > 0 ? ", " : "") + NameOf(entries, words[i]);
			if (shown < words.size())
				summary += " +" + std::to_string(words.size() - shown);
			if (summary.size() <= most)
				break;
		}
		return summary;
	}

	namespace {
		typedef const char* (*Namer)(unsigned int);

		// One bound, as a number or by the name it has.
		std::string Bound(int bound, Namer name) {
			return name ? std::string(name((unsigned int)bound)) : std::to_string(bound);
		}

		// "4", "2-4", "2+" or "up to 4", for a count or a level between bounds,
		// or "Vex to Sur", "Ber+" or "up to Ber" for bounds that have names.
		std::string Between(int min, int max, Namer name = nullptr) {
			auto said = [name](int bound) { return Bound(bound, name); };
			if (min != ConditionRows::NoBound && min == max)
				return said(min);
			if (min > 0 && max != ConditionRows::NoBound)
				return said(min) + (name ? " to " : "-") + said(max);
			if (min > 0)
				return said(min) + "+";
			if (max != ConditionRows::NoBound)
				return "up to " + said(max);
			return std::string();
		}

		void Say(std::vector<std::string>& also, const char* what, int min, int max,
				Namer name = nullptr) {
			std::string between = Between(min, max, name);
			if (!between.empty())
				also.push_back(std::string(what) + " " + between);
		}
	}

	std::string Describe(const std::vector<Entry>& entries, const ConditionRows::Rows& rows,
			size_t most, const ConditionStats::SkillNamer& skillName) {
		using namespace ConditionRows;

		std::string said = Summary(entries, Words(rows.items), most);
		if (rows.quality != AnyQuality) {
			std::string quality = QualityLabel(rows.quality);
			said = said.empty() ? quality + " items" : quality + " " + said;
		}

		std::vector<std::string> also;
		std::vector<std::string> excluded = Words(rows.notItems);
		if (!excluded.empty())
			also.push_back("not " + Summary(entries, excluded, most));

		static const char* const GradeNames[] = { "normal", "exceptional", "elite" };
		std::string grades;
		for (int i = 0; i < 3; i++)
			if (rows.grades & (1u << i))
				grades += (grades.empty() ? "" : " or ") + std::string(GradeNames[i]);
		if (!grades.empty())
			also.push_back(grades);
		if (rows.make != AnyMake)
			also.push_back(Lower(MakeLabel(rows.make)));

		if (rows.ethereal == IsEthereal)
			also.push_back("ethereal");
		else if (rows.ethereal == NotEthereal)
			also.push_back("not ethereal");
		if (rows.identified != Either)
			also.push_back(rows.identified == Yes ? "identified" : "unidentified");
		if (rows.runeword != Either)
			also.push_back(rows.runeword == Yes ? "runeword" : "not a runeword");
		if (rows.fools != Either)
			also.push_back(rows.fools == Yes ? "Fool's mod" : "no Fool's mod");

		std::string sockets = Between(rows.minSockets, rows.maxSockets);
		if (!sockets.empty())
			also.push_back(sockets == "0" ? "no sockets" : sockets == "1" ? "1 socket" :
				sockets + " sockets");
		Say(also, "level", rows.minLevel, rows.maxLevel);
		Say(also, "rune", rows.minRune, rows.maxRune, RuneLabel);
		Say(also, "gem grade", rows.minGem, rows.maxGem, GemGradeLabel);
		if (rows.gemType != 0)
			also.push_back(GemTypeLabel(rows.gemType));

		// A run of rows each an alternative to the one before reads as one thing
		// asked, with "or" between them.
		for (size_t i = 0; i < rows.stats.size(); i++) {
			std::string asked = ConditionStats::Describe(rows.stats[i], skillName);
			if (rows.stats[i].orPrevious && !also.empty())
				also.back() += " or " + asked;
			else
				also.push_back(asked);
		}

		if (rows.gameType != EitherGame)
			also.push_back(Lower(GameTypeLabel(rows.gameType)));
		if (rows.charClass > CharClasses)
			also.push_back(std::string("not playing ") + CharClassLabel(rows.charClass - CharClasses));
		else if (rows.charClass != 0)
			also.push_back(std::string("playing ") + CharClassLabel(rows.charClass));
		Say(also, "filter level", rows.minFilter, rows.maxFilter);
		Say(also, "character level", rows.minChar, rows.maxChar);
		if (rows.difficulty != 0)
			also.push_back(DifficultyLabel(rows.difficulty));
		if (!rows.more.empty())
			also.push_back(rows.more);

		if (said.empty() && also.empty())
			return "Every item";
		// With no item or quality to lead with, what else is asked leads.
		for (const std::string& each : also) {
			if (said.empty())
				said = Capitalised(each);
			else
				said += ", " + each;
		}
		return said;
	}

	std::string Backwards(const ConditionRows::Rows& rows) {
		using namespace ConditionRows;
		struct Range {
			const char* label;
			int min, max;
			Namer name;
		};
		const Range ranges[] = {
			{ "Sockets", rows.minSockets, rows.maxSockets, nullptr },
			{ "Item level", rows.minLevel, rows.maxLevel, nullptr },
			{ "Rune", rows.minRune, rows.maxRune, RuneLabel },
			{ "Gem grade", rows.minGem, rows.maxGem, GemGradeLabel },
			{ "Filter level", rows.minFilter, rows.maxFilter, nullptr },
			{ "Char level", rows.minChar, rows.maxChar, nullptr },
		};
		for (const Range& range : ranges)
			if (ConditionRows::Backwards(range.min, range.max))
				return std::string(range.label) + " " + Bound(range.min, range.name) + " to " +
					Bound(range.max, range.name) + " runs backwards";
		return std::string();
	}
}
