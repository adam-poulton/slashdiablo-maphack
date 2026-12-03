#include "TokenCompletions.h"
#include <algorithm>
#include <cstdlib>
#include <mutex>
#include "../Codex/StatVocabulary.h"
#include "../Item/StatHelp.h"
#include "../../StatDescriptions.h"
#include "../../TableReader.h"

namespace TokenCompletions {
	namespace {
		// Every stat ItemStatCost.txt carries, in the order of their numbers. Two
		// can read alike, and are told apart by the number shown beside each.
		// Worked out the first time the table and the strings that word it are
		// both in, and kept: neither changes after that.
		const std::vector<LabelTokens::StatEntry>& GameStats() {
			static std::mutex lock;
			static std::vector<LabelTokens::StatEntry> stats;
			std::lock_guard<std::mutex> held(lock);
			if (!stats.empty() || !StatDescriptions::IsInitialized())
				return stats;

			std::vector<std::string> names;
			std::vector<int> numbers;
			for (int i = 0; i < Tables::ItemStatCost.size(); i++) {
				JSONObject* row = Tables::ItemStatCost.entryAt(i);
				const std::string name = row ? row->getString("Stat") : std::string();
				const std::string id = row ? row->getString("ID") : std::string();
				if (name.empty() || id.empty())
					continue;
				names.push_back(name);
				numbers.push_back(std::atoi(id.c_str()));
			}
			std::vector<StatVocabulary::Entry> worded = StatVocabulary::Worded(names, false);
			for (size_t i = 0; i < worded.size(); i++)
				stats.push_back({ numbers[i], worded[i].label, worded[i].stat,
					StatHelp::For(worded[i].stat) });
			std::stable_sort(stats.begin(), stats.end(),
				[](const LabelTokens::StatEntry& one, const LabelTokens::StatEntry& two) {
					return one.number < two.number;
				});
			return stats;
		}

		void AddStats(const std::string& typed, Drawing::Completions& found) {
			for (const LabelTokens::StatEntry* stat : LabelTokens::MatchingStats(typed, GameStats())) {
				Drawing::Completion each;
				each.label = stat->label;
				each.detail = std::to_string(stat->number);
				each.insert = LabelTokens::WrittenStat(stat->number);
				each.caret = (unsigned int)each.insert.length();
				each.help = stat->help;
				// The table's name, where it is not the label: it finds the stat too,
				// and tells apart two that are described alike.
				if (stat->label != stat->stat)
					each.help += (each.help.empty() ? "(" : " (") + stat->stat + ")";
				found.offered.push_back(each);
			}
		}

		void AddTokens(const std::string& word, LabelTokens::Where where,
				Drawing::Completions& found) {
			for (const LabelTokens::Token* token : LabelTokens::Matching(word, where)) {
				Drawing::Completion each;
				each.label = token->Shown();
				each.detail = LabelTokens::KindName(token->kind);
				each.swatch = LabelTokens::MapColor(*token);
				each.help = token->help;
				each.insert = token->Written();
				each.caret = (unsigned int)token->Caret();
				each.more = token->Unfinished();
				found.offered.push_back(each);
			}
		}
	}

	Drawing::Completions At(const std::string& text, unsigned int caret, LabelTokens::Where where) {
		Drawing::Completions found;
		LabelTokens::Typed typed;
		if (!LabelTokens::TypedAt(text, caret, typed))
			return found;
		found.from = (unsigned int)typed.from;
		found.length = (unsigned int)typed.length;
		std::string afterStat;
		if (LabelTokens::TypingStat(typed.word, afterStat))
			AddStats(afterStat, found);
		else
			AddTokens(typed.word, where, found);
		return found;
	}

	Drawing::Inputhook* OfferTokens(Drawing::Inputhook* box, LabelTokens::Where where) {
		new Drawing::Completionhook(box, [where](const std::string& text, unsigned int caret) {
			return At(text, caret, where);
		});
		return box;
	}
}
