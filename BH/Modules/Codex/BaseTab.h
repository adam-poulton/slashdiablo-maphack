#pragma once
#include <string>
#include <vector>
#include "../../Catalogue/Source.h"
#include "../../Catalogue/StatIndex.h"
#include "../Window/UIPanel.h"
#include "CodexSummary.h"

// The base items panel: every item the game can drop before anything is made of
// it, in a table under its item type, with its tier, what it asks of a
// character and the sockets it can have, and beside it the description of the
// one in hand. Laid out and driven the same way as the sets panel. Over the
// table is the choice of every tier or one of the three.
//
// A view onto the stat index, scoped to the bases. What the player types becomes
// a query with one text criterion, so the panel holds no bases of its own and
// matches nothing for itself: what it draws is the answer it was given.
class BaseTab : public UIPanel {
	private:
		Drawing::Tablehook* table;
		Drawing::Segmentedhook* tiers;

		// What the row under the mouse, or the one picked, says about itself.
		CodexSummary* summary;

		// Which of the tiers' options is chosen, as it is until the game is
		// closed, and what the table was last filled for.
		unsigned int tier;
		unsigned int shownTier;

		// A row of the table to each, in the order the index answers in, and of
		// the tier chosen only.
		std::vector<StatIndex::Result> results;
		unsigned int shownTypes;	// headings pushed, for the status line
		bool foldOnPush;			// fold the types on the next rows pushed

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
		BaseTab(Drawing::UI* ui);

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
