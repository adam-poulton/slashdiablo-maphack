#pragma once
#ifdef BH_AGENT

#include <string>
#include "../Forge/MarkerList.h"
#include "../Window/UIPanel.h"
#include "../../Drawing/MapIcon/MapIconStyle.h"
#include "../../Drawing/Motion/Fold.h"

// One of each control down a grid: what it is called, then it switched on in
// each way it can be set, then the same switched off. Everything is where a
// number says, so a scenario can point at a control without measuring for it.
class GalleryControlsPanel : public UIPanel {
	private:
		// What the controls show. A control keeps a pointer to its value, so
		// each has one of its own here that outlives it.
		bool flags[16];
		unsigned int numbers[20];
		unsigned int flagCount, numberCount;
		MapIconStyle iconStyles[2];		// the icon dropdowns', switched on and off
		unsigned int iconRow;
		bool iconsBuilt;

		// The icon dropdowns measure their options as they are made, so they
		// are made as the panel first draws.
		void BuildIconRow();

		bool* Flag(bool value);
		unsigned int* Number(unsigned int value);

		// Puts a control on a row of the grid, its text on the row's line of
		// text. The inset is how far down the control its own text is drawn.
		void Put(Drawing::Hook* hook, unsigned int x, unsigned int row, unsigned int inset);
		void Put(Drawing::Hook* hook, unsigned int x, unsigned int row);
		void Caption(unsigned int row, const char* text);

	public:
		GalleryControlsPanel(Drawing::UI* ui);

		void OnDraw();
		unsigned int GetMinWidth();
		unsigned int GetMinHeight();
};

// The list in the two ways it is used: rows under headings that fold, with
// more of them than fit so that it scrolls, and rows that are ticked. Beside
// them the Forge's list, with groups under groups, one of them folded. Under them
// two lists whose rows are carried from one to the other, the first in order.
class GalleryListsPanel : public UIPanel {
	private:
		Drawing::Listhook* grouped;
		Drawing::Listhook* ticked;
		MarkerListhook* nested;
		std::vector<MarkerListRow> tree;
		Drawing::Listhook* ordered;
		Drawing::Listhook* loose;
		std::vector<std::string> orderedNames, looseNames;
		bool namesChanged;
		bool filled;
		unsigned int laidOutWidth, laidOutHeight;

		void Fill();
		void Carry(bool fromOrdered, int row, bool toOrdered, unsigned int at);

	public:
		GalleryListsPanel(Drawing::UI* ui);

		void OnDraw();
		unsigned int GetMinWidth();
		unsigned int GetMinHeight();
};

// The tokens themselves: each fill as a swatch, each text role as a line drawn
// in it, the fonts, and the steps of spacing and the heights as bars.
class GalleryTokensPanel : public UIPanel {
	private:
		void Heading(unsigned int x, unsigned int y, const char* text);
		void Swatch(unsigned int x, unsigned int y, const char* name, int fill);
		void Role(unsigned int x, unsigned int y, const char* name, TextColor color);
		void Bar(unsigned int x, unsigned int y, const char* name, int width, int height, int value);

	public:
		GalleryTokensPanel(Drawing::UI* ui);

		unsigned int GetMinWidth();
		unsigned int GetMinHeight();
};

// Containers laying a panel out: rows in a column, each sharing its width
// between a label, something that grows and something at the far end, so
// that dragging the window's corner shows what follows the window and what
// keeps its size, and which fields come to sit side by side. The fields are in a
// part that folds.
class GalleryLayoutPanel : public UIPanel {
	private:
		Drawing::Flexhook* root;
		Drawing::Listhook* list;
		bool filled;
		unsigned int difficulty;
		bool hellOnly;
		Drawing::Fold fieldsFold;

	public:
		GalleryLayoutPanel(Drawing::UI* ui);

		void OnDraw();
		unsigned int GetMinWidth();
		unsigned int GetMinHeight();
};

// The rest of what a panel is built from: badges, a choice laid out two ways,
// a bar of progress, a form's fields with a hint and with an error, banners,
// what an empty panel says, and buttons of each kind, four of which open a
// menu, a dialog, a dialog with two ways to go ahead, and a toast.
class GalleryMorePanel : public UIPanel {
	private:
		Drawing::Flexhook* root;
		Drawing::Menuhook* menu;
		Drawing::Dialoghook* dialog;
		Drawing::Buttonhook* menuButton;
		unsigned int view, clock;
		bool wantMenu, wantDialog, wantToast;
		bool wantChoice = false, wantList = false, wantWarning = false;

	public:
		GalleryMorePanel(Drawing::UI* ui);
		~GalleryMorePanel();

		void OnDraw();
		unsigned int GetMinWidth();
		unsigned int GetMinHeight();
};

// A table: headings that sort, words that wrap in their column, one of them for
// two lines at the most, a cell of two lines, a column of ticks and one of
// figures, and more rows than fit so that it scrolls. Its rows are picked, the one
// picked has an action at its end, and what was last done is said under it. Most
// rows have a tick box, which is clicked apart from its row. The tick box over the
// table puts the rows under headings that fold.
class GalleryTablePanel : public UIPanel {
	private:
		Drawing::Flexhook* root;
		Drawing::Tablehook* table;
		Drawing::Texthook* said;
		bool sectioned;
		bool shownSectioned;	// what the rows were last pushed as
		bool filled;
		std::vector<bool> ticked;	// by row

		void PushRows();

	public:
		GalleryTablePanel(Drawing::UI* ui);

		void OnDraw();
		bool OnKey(bool up, BYTE key);
		unsigned int GetMinWidth();
		unsigned int GetMinHeight();
};

#endif
