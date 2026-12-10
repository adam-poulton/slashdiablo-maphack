#pragma once
#include <string>
#include <vector>
#include "../../Catalogue/Source.h"
#include "../../Catalogue/StatIndex.h"
#include "../Window/UIPanel.h"
#include "CodexSummary.h"

// The Horadric Cube panel, laid out and driven the same way as the sets panel:
// a table of what each recipe makes and what it takes, under the heading the
// catalogue put it in, and beside it the description of the one in hand.
//
// A view onto the stat index, scoped to the recipes. What the player types
// becomes a query with one text criterion, so the panel holds no recipes of its
// own and matches nothing for itself: what it draws is the answer it was given,
// gathered under the headings the catalogue put its recipes in.
class RecipeTab : public UIPanel {
	private:
		Drawing::Tablehook* table;

		// What the row under the mouse, or the one picked, says about itself.
		CodexSummary* summary;

		// A row of the table to each, in the order the index answers in.
		std::vector<StatIndex::Result> results;
		unsigned int shownHeadings;	// headings pushed, for the status line
		bool foldOnPush;			// fold the headings on the next rows pushed

		std::string search;			// what the player typed, always lowercase
		int shownSummary;			// row the summary was built for, or -1
		bool catalogueLoaded;
		bool columnsSet;
		bool needsRefresh;

		void SetColumns();
		void RunQuery();
		void PushRows();

		std::vector<Drawing::TooltipLine> BuildSummaryLines(
				const Catalogue::Source& recipe);
		void UpdateSummary();

	public:
		RecipeTab(Drawing::UI* ui);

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
