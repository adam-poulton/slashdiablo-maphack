#pragma once
#include <vector>
#include "../../Drawing.h"

// The frame every panel of the codex is built in: its list, and what the row in
// hand says about itself, which is the description the game would give the
// item, as lines of text.
//
// Where the panel is wide enough the description is docked in a pane of its own
// down the panel's right side, and the list gives up that much width to it. The
// pane is always there, so nothing the description says ever covers the list it
// was raised from, and one too long for the pane scrolls. In a narrower panel
// there is no room to spare, and the description floats beside the window as a
// tooltip instead.
//
// A panel fills the list, hands over the lines when the row changes and says
// each frame whether there is a row to describe; where the list is put, and
// which of the two ways the description is shown, are not the panel's business.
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

		std::vector<Drawing::TooltipLine> lines;
		bool docked;
		bool shown;

		// The width the pane's lines were last wrapped to. The pane is given its
		// width as it is drawn, so the lines are wrapped again once it has
		// changed.
		unsigned int filledWidth;

		// Fills the pane with the lines, wrapped to the width it has now.
		void FillPane();

		// Whether the pointer is on the docked pane.
		bool OverPane();

	public:
		CodexSummary(Drawing::UITab* tab);

		// The panel's list, which is given whatever the pane leaves it.
		Drawing::Listhook* GetList() { return list; };

		// Fits the list and the pane to the tab as it now is. Called every
		// frame, ahead of anything that asks where either is.
		void Fit();

		// What to say about the row in hand. Measures text, so call it from the
		// draw thread.
		void SetLines(const std::vector<Drawing::TooltipLine>& newLines);

		// Called every frame: Show() while there is a row to describe, after
		// SetLines() where the row has changed, and Hide() while there is none.
		void Show();
		void Hide();
};
