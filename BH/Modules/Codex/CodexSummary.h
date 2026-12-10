#pragma once
#include <functional>
#include <vector>
#include "../../Catalogue/Source.h"
#include "../../Drawing.h"

// The frame every panel of the codex is built in: its rows, and what the row in
// hand says about itself, which is the description the game would give the
// item, as lines of text, under a picture of it where it has one and pictures
// are shown.
//
// The rows are a table where several things are read of each of them, under
// headings that sort them, and a list otherwise. Either way a row is picked,
// and what the panel says of it is beside it.
//
// Where the panel is wide enough the description is docked in a pane of its own
// down the panel's right side, and the list gives up that much width to it. The
// pane is always there, so nothing the description says ever covers the list it
// was raised from, and one too long for the pane scrolls, its picture with it.
// In a narrower panel there is no room to spare, and the description floats
// beside the window as a tooltip instead, without its picture where the screen
// is too short for both.
//
// A panel fills the list, hands over the lines when the row changes and says
// each frame whether there is a row to describe; where the list is put, and
// which of the two ways the description is shown, are not the panel's business.
//
// A panel can offer a row as the start of a rule in the Forge: the selected row
// by a plus at the end of it, and the row described by a link at the foot of the
// pane where that is docked.
//
// A panel whose rows are not items says more of one than lines under a picture:
// it fills the docked pane itself, with whatever it has to show and to be
// clicked, and gives lines for the tooltip, which only reads.
class CodexSummary {
	public:
		// What the panel's rows are held in.
		enum Rows { InList, InTable };

		// Fills the docked pane, which is empty, with rows as wide as given.
		typedef std::function<void(Drawing::Scrollhook* pane, unsigned int width)> Filler;

	private:
		Drawing::UITab* tab;
		Drawing::Tooltiphook* floating;

		// The list, and beside it the docked pane: clear space, a line down its
		// near side, and the description in a box that scrolls, over what the
		// pane says while there is no row in hand.
		Drawing::Flexhook* root;
		Drawing::Flexhook* toolbar;		// over the rows, and out of the way until asked for
		Drawing::Listhook* list;		// one of the two, and NULL for the other
		Drawing::Tablehook* table;
		Drawing::Flexhook* side;
		Drawing::Scrollhook* pane;
		Drawing::Emptyhook* hint;
		Drawing::Flexhook* foot;		// holds the link, while there is a row to make a rule of

		// Whether a row can start a rule, and what makes it. Neither is set where
		// the panel offers no rules.
		std::function<bool(int)> offered;
		std::function<void(int)> make;

		int described;		// the row the description is of, -1 for none

		std::vector<Drawing::TooltipLine> lines;
		Filler filler;							// in place of the lines, in the docked pane
		Drawing::ItemPicture picture;
		const Drawing::ItemImage* image;		// NULL for none, or none shown
		bool imageWanted;						// whether images were shown when it was found
		bool docked;
		bool shown;

		// The width the pane's lines were last wrapped to. The pane is given its
		// width as it is drawn, so the lines are wrapped again once it has
		// changed.
		unsigned int filledWidth;

		// The pane's share of the panel, and the least and most it is wide.
		unsigned int panePercent, paneLeast, paneMost;

		// Finds the picture, where pictures are shown.
		void FindImage();

		// Fills the pane with the lines, wrapped to the width it has now.
		void FillPane();

		void MakeRule(int row);
		void ShowFoot();
		int HoveredRow();

	public:
		CodexSummary(Drawing::UITab* tab, Rows rows = InList);

		// Whether any panel pictures its items. A description on screen follows it
		// from the next frame.
		static void SetImagesShown(bool shown);

		// The panel's list or its table, whichever it was built with, which is
		// given whatever the pane leaves it.
		Drawing::Listhook* GetList() { return list; };
		Drawing::Tablehook* GetTable() { return table; };

		// A row over the list, as wide as it, for the controls that say what the
		// list holds. There is none until a panel asks for it.
		Drawing::Flexhook* GetToolbar();

		// What the pane says while there is no row in hand.
		void SetHint(const std::string& text);

		// How much of the panel the docked pane takes, for a panel whose list
		// needs more of it than a list of items does.
		void SetPaneShare(unsigned int percent, unsigned int least, unsigned int most);

		// Offers rows as the start of a rule in the Forge. canStart is asked of any
		// row number, -1 and ones past the last among them, and start is called
		// only for a row it says yes to.
		void OfferRules(std::function<bool(int)> canStart, std::function<void(int)> start);

		// The same for a panel whose rows are items, where sourceAt says what a
		// row stands for, NULL for a heading, and catalogue gives everything of
		// its kind.
		void OfferItemRules(std::function<const Catalogue::Source*(int)> sourceAt,
			std::function<const std::vector<Catalogue::Source>&()> catalogue);

		// Fits the list and the pane to the tab as it now is. Called every
		// frame, ahead of anything that asks where either is.
		void Fit();

		// What to say about the row in hand, and what to picture over it, if it
		// has a picture. Measures text, and reads the picture the first time it is
		// wanted, so call it from the draw thread.
		void SetLines(const std::vector<Drawing::TooltipLine>& newLines,
			const Drawing::ItemPicture& newPicture = Drawing::ItemPicture());

		// The same for a row that fills the docked pane itself. The filler is
		// called now and whenever the pane's width changes, until the next row
		// is given.
		void SetContent(const std::vector<Drawing::TooltipLine>& newLines, Filler fill);

		// Fills the pane again from the filler it was given, for a row that has
		// changed what it has to say.
		void Refill();

		// Called every frame: Show() with the row described while there is one,
		// after SetLines() where the row has changed, and Hide() while there is
		// none.
		void Show(int row);
		void Hide();
};
