#pragma once
#include <string>
#include <vector>
#include "../../Catalogue/StatIndex.h"
#include "../Window/UIPanel.h"
#include "CodexSummary.h"

class QueryBuilder;

// The set items panel, laid out and driven the same way as the runewords and
// uniques panels: a table of every piece under its set, with the base it is
// made on and the level it asks for, and beside it the description of the one
// in hand.
//
// A view onto the stat index, scoped to the pieces of a set. What the player
// types becomes a text criterion, and the conditions the window shares
// between its panels become criteria beside it, so the panel holds no pieces of its own
// and matches nothing for itself: what it draws is the answer it was given. A set's own bonuses are a source of their own, which the panel asks
// the catalogue for when it describes one of that set's pieces.
class SetTab : public UIPanel {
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

		// A row of the table to each, in the order the index answers in.
		std::vector<StatIndex::Result> results;
		unsigned int shownSets;		// headings pushed, for the status line
		bool foldOnPush;			// fold the sets on the next rows pushed

		std::string search;			// what the player typed, always lowercase
		int shownSummary;			// row the summary was built for, or -1
		bool catalogueLoaded;
		bool columnsSet;
		bool needsRefresh;

		void SetColumns();
		void RunQuery();
		void PushRows();

		std::vector<Drawing::TooltipLine> BuildSummaryLines(
				const Catalogue::Source& piece);
		void UpdateSummary();

	public:
		SetTab(Drawing::UI* ui, QueryBuilder* conditions);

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
