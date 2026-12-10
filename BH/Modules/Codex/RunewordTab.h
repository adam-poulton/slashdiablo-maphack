#pragma once
#include <string>
#include <vector>
#include "../../Catalogue/StatIndex.h"
#include "../Window/UIPanel.h"
#include "CodexSummary.h"

class QueryBuilder;

// The runewords panel, laid out and driven the same way as the uniques panel:
// a table of every runeword with its runes and the level it asks for, and
// beside it the description of the one in hand.
//
// A view onto the stat index, scoped to the runewords. What the player
// types becomes a text criterion, and the conditions the window shares
// between its panels become criteria beside it, so the panel holds no runewords of its own
// and matches nothing for itself: what it draws is the answer it was given.
class RunewordTab : public UIPanel {
	private:
		Drawing::Tablehook* table;

		// What the row under the mouse, or the one picked, says about itself.
		CodexSummary* summary;

		// The stat conditions the window shares between its panels, and the
		// revision the table was last filled against, so a condition changed
		// while another panel was in front is noticed on coming back to this
		// one.
		QueryBuilder* conditions;
		unsigned int conditionsRevision;

		std::vector<StatIndex::Result> results;
		std::string search;			// what the player typed, always lowercase
		int shownSummary;			// row the summary was built for, or -1
		bool catalogueLoaded;
		bool columnsSet;
		bool needsRefresh;

		void SetColumns();
		void RunQuery();
		void PushRows();

		std::vector<Drawing::TooltipLine> BuildSummaryLines(
				const Catalogue::Source& source);
		void UpdateSummary();

	public:
		RunewordTab(Drawing::UI* ui, QueryBuilder* conditions);

		std::vector<ChatCommand> GetCommands();
		void OnDraw();
		bool OnKey(bool up, BYTE key);
		void OnClose();
		void Search(const std::string& text);
		void OnSearchSubmitted();
		std::string GetSearchPlaceholder();
		std::string GetStatus();
		unsigned int GetMinWidth();
};
