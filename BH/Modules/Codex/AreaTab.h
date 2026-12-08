#pragma once
#include <atomic>
#include <functional>
#include <string>
#include <vector>
#include "../../Catalogue/Bestiary.h"
#include "../Window/UIPanel.h"
#include "BestiaryText.h"
#include "BestiaryView.h"
#include "CodexSummary.h"

// The areas panel: every area of the game under its act, with its level at the
// difficulty chosen and how many of the kinds of monster its own lists spawn
// nothing of each element gets through. The list is narrowed to the area levels
// asked for over it.
//
// The row in hand is described in the docked pane: the area, its act and level,
// and every monster found there with what it resists, each a link to its row on
// the Monsters panel.
class AreaTab : public UIPanel {
	private:
		Drawing::Listhook* list;
		CodexSummary* summary;

		// The difficulty the figures are for, which the window's panels share,
		// and the one the rows were last built for.
		unsigned int* difficulty;
		unsigned int shownDifficulty;

		// The ends of the area levels asked for, as typed, and as last read.
		Drawing::Inputhook* lowest;
		Drawing::Inputhook* highest;
		BestiaryText::LevelSpan span;

		std::function<void(int)> toMonster;

		// The area each row stands for by its place in the book, -1 for a
		// heading.
		std::vector<int> rowAreas;
		unsigned int shownCount;	// rows that are areas, for the status line

		std::string search;			// what the player typed, always lowercase
		int shownSummary;			// row the summary was built for, or -1
		bool loaded;
		bool columnsSet;
		bool needsRefresh;
		bool keepSelection;			// the rows about to be pushed are the same areas

		// The area a link asked for, selected at the next draw. -1 for none.
		std::atomic<int> wanted;
		BestiaryView::RestingPointer pointer;

		void SetColumns();
		void PushRows();
		int RowOf(int area);
		void OpenWanted();

		std::vector<Drawing::TooltipLine> Lines(int area);
		void FillPane(Drawing::Scrollhook* pane, unsigned int width, int area);
		void UpdateSummary();

	public:
		AreaTab(Drawing::UI* ui, unsigned int* difficulty);

		void SetLinks(std::function<void(int)> monster);

		// Brings an area's row into view and selects it, at the next draw. The
		// levels asked for are let go of where they leave the area out.
		void Open(int area);

		std::vector<ChatCommand> GetCommands();
		void OnDraw();
		bool OnKey(bool up, BYTE key);
		void OnClose();
		void Search(const std::string& text);
		void OnSearchSubmitted();
		std::string GetSearchPlaceholder();
		std::string GetStatus();
};
