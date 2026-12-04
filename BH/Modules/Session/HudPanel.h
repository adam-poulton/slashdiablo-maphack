#pragma once
#include <string>
#include <vector>
#include "../Tracking/ListRows.h"
#include "../Window/UIPanel.h"
#include "HudLayout.h"

class HudPreview;

// The HUD tab of the session window: which figures each view of the HUD shows
// and in what order, what the HUD is drawn in, and how that looks.
//
// The view being changed is the view the HUD is in, so the HUD over the game
// changes as it is worked on. Every change is made as it is clicked.
class HudPanel : public UIPanel {
	public:
		explicit HudPanel(Drawing::UI* ui);

		void OnDraw();
		void OnOpen();
		bool OnKey(bool up, BYTE key);
		void Search(const std::string& text);
		std::string GetSearchPlaceholder() { return "Search available figures"; }
		std::string GetStatus() { return status; }
		unsigned int GetMinWidth();
		unsigned int GetMinHeight();

	private:
		// A name and the control after it, the names all as wide as the widest.
		struct LookLine {
			Drawing::Flexhook* line;
			Drawing::Texthook* label;
		};

		Drawing::Flexhook* root;
		Drawing::Buttonhook* position;
		Drawing::Flexhook* lists;

		// The figures the view shows, in order, and the ones it could.
		Drawing::Flexhook* shown;
		Drawing::Listhook* shownList;
		Drawing::Listhook* otherList;

		// What the HUD is drawn in, under the two of them.
		Drawing::Flexhook* bottom;
		Drawing::Flexhook* look;
		Drawing::Combohook* sizeBox;
		Drawing::Combohook* nameBox;
		Drawing::Combohook* figureBox;
		std::vector<LookLine> lookLines;
		HudPreview* preview;

		HudLayout::View view;		// the one the page was last drawn for
		HudLayout::Choice choice;
		HudLayout::Choice others;	// the rows of the other list, as searched, FigureCount for a heading

		// The one figure picked out of the two lists, or FigureCount, and the row
		// of each list it was last put on.
		HudLayout::Figure picked;
		int shownPick, otherPick;

		// What each list was last given.
		std::vector<ListRows::Row> shownRows;
		std::vector<ListRows::Row> otherRows;

		std::string search;			// what the window's search box holds
		std::string status;
		bool foldOwed;				// the groups but the first are still to be folded
		unsigned long long refreshedAt;
		bool measured;				// what waits for the first draw has been measured

		Drawing::Flexhook* AddLook(const char* text);
		Drawing::Listhook* AddList(Drawing::Flexhook* column, const char* title);

		void Measure();
		void ReadPick();
		void ShowPick();
		void Dropped(const HudLayout::Choice& from, const Drawing::ListDrop& drop);
		void Add(int row);
		void Remove(int row);
		void Keep();
		void Refresh();
};
