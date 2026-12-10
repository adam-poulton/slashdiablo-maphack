#pragma once
#include <string>
#include <vector>
#include "../../Catalogue/StatIndex.h"
#include "../Window/UIPanel.h"
#include "CodexSummary.h"

class QueryBuilder;

// The unique items panel, laid out and driven the same way as the runewords
// panel: a table of every unique with the base it is made on and the level it
// asks for, and beside it the description of the one in hand.
//
// A view onto the stat index, scoped to the uniques. What the player
// types becomes a text criterion, and the conditions the window shares
// between its panels become criteria beside it, so the panel holds no uniques of its own
// and matches nothing for itself: what it draws is the answer it was given.
//
// The uniques are listed by name, or gathered under the kind of base each is
// made on, as the player chooses over the table.
class UniqueTab : public UIPanel {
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

		// Whether the uniques are gathered under their kinds of base, as the tick
		// box over the table has it until the game is closed, and what the table
		// was last filled for.
		bool grouped;
		bool shownGrouped;
		unsigned int shownTypes;	// the kinds of base listed, for the status line
		bool foldOnPush;			// fold the kinds on the next rows pushed

		std::vector<StatIndex::Result> results;

		// The unique on each row of the table, which gathering them puts in
		// another order than the results are in.
		std::vector<const Catalogue::Source*> rowSources;

		std::string search;			// what the player typed, always lowercase
		int shownSummary;			// row the summary was built for, or -1
		bool catalogueLoaded;
		bool columnsSet;
		bool needsRefresh;

		void SetColumns();
		void RunQuery();
		void PushRows();
		bool IsNarrowed();

		std::vector<Drawing::TooltipLine> BuildSummaryLines(
				const Catalogue::Source& source);
		void UpdateSummary();

	public:
		UniqueTab(Drawing::UI* ui, QueryBuilder* conditions);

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
