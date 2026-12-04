#pragma once
#include <functional>
#include <vector>
#include "../../Catalogue/Source.h"
#include "../../Drawing.h"

// The frame every panel of the codex is built in: its list, and what the row in
// hand says about itself, which is the description the game would give the
// item, as lines of text, under a picture of it where it has one and pictures
// are shown.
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
// A panel whose rows are items can offer the one selected as the start of a rule
// in the Forge: by a plus at the end of its row, and by a link at the foot of
// the pane where that is docked.
class CodexSummary {
	private:
		Drawing::UITab* tab;
		Drawing::Tooltiphook* floating;

		// The list, and beside it the docked pane: clear space, a line down its
		// near side, and the description in a box that scrolls, over what the
		// pane says while there is no row in hand.
		Drawing::Flexhook* root;
		Drawing::Listhook* list;
		Drawing::Flexhook* side;
		Drawing::Scrollhook* pane;
		Drawing::Emptyhook* hint;
		Drawing::Flexhook* foot;		// holds the link, while there is a row to make a rule of

		// What a row stands for, or NULL for a heading, and everything of its kind.
		// Neither is set where the panel offers no rules.
		std::function<const Catalogue::Source*(int)> sourceAt;
		std::function<const std::vector<Catalogue::Source>&()> catalogue;

		std::vector<Drawing::TooltipLine> lines;
		Drawing::ItemPicture picture;
		const Drawing::ItemImage* image;		// NULL for none, or none shown
		bool imageWanted;						// whether images were shown when it was found
		bool docked;
		bool shown;

		// The width the pane's lines were last wrapped to. The pane is given its
		// width as it is drawn, so the lines are wrapped again once it has
		// changed.
		unsigned int filledWidth;

		// Finds the picture, where pictures are shown.
		void FindImage();

		// Fills the pane with the lines, wrapped to the width it has now.
		void FillPane();

		void MakeRule(int row);

		// Whether the pointer is on the docked pane.
		bool OverPane();

	public:
		CodexSummary(Drawing::UITab* tab);

		// Whether any panel pictures its items. A description on screen follows it
		// from the next frame.
		static void SetImagesShown(bool shown);

		// The panel's list, which is given whatever the pane leaves it.
		Drawing::Listhook* GetList() { return list; };

		// Offers the selected row as the start of a rule in the Forge. sourceAt is
		// asked of any row number, -1 and ones past the last among them.
		void OfferRules(std::function<const Catalogue::Source*(int)> sourceAt,
			std::function<const std::vector<Catalogue::Source>&()> catalogue);

		// Fits the list and the pane to the tab as it now is. Called every
		// frame, ahead of anything that asks where either is.
		void Fit();

		// What to say about the row in hand, and what to picture over it, if it
		// has a picture. Measures text, and reads the picture the first time it is
		// wanted, so call it from the draw thread.
		void SetLines(const std::vector<Drawing::TooltipLine>& newLines,
			const Drawing::ItemPicture& newPicture = Drawing::ItemPicture());

		// Called every frame: Show() while there is a row to describe, after
		// SetLines() where the row has changed, and Hide() while there is none.
		void Show();
		void Hide();
};
