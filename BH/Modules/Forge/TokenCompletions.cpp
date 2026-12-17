#include "TokenCompletions.h"
#include "../Item/GameStats.h"

namespace TokenCompletions {
	namespace {
		void AddStats(const std::string& typed, Drawing::Completions& found) {
			for (const LabelTokens::StatEntry* stat : LabelTokens::MatchingStats(typed, GameStats::All())) {
				Drawing::Completion each;
				each.label = stat->label;
				each.detail = std::to_string(stat->number);
				each.insert = LabelTokens::WrittenStat(stat->number);
				each.caret = (unsigned int)each.insert.length();
				if (stat->help != stat->label)
					each.help = stat->help;
				// The table's name, where it is not the label: it finds the stat too.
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
