#pragma once
#include <functional>
#include <string>
#include <vector>
#include "../../Drawing.h"
#include "RaceRows.h"
#include "SplitRoute.h"

// The race window while a route is being changed, in two parts with a rule
// between them. On the left the route: its name in a box to type over, and its
// splits in the order they are run in. On the right the splits there are to add,
// under a box that narrows them and is where a level to add is typed. A split is
// carried to its place from either, and carried out of the route to remove it.
//
// Every change is written as it is made. The page has no buttons of its own: the
// window's footer offers to confirm the route, which goes back to the run page,
// or to discard it, which goes back with the route as it was before, and with a
// route just made gone.
class EditPage {
	public:
		explicit EditPage(Drawing::HookGroup* group);

		void SetShown(bool show);

		// Starts changing a route, by its id. One just made starts with the
		// caret in its name and all of it selected.
		void Begin(const std::string& id, bool made);

		// Whether the route is one just made, and whether it can be put back or
		// taken out, which it cannot while routes cannot be changed.
		bool IsMade() const { return made; }
		bool CanDiscard() const { return editable; }

		// Asked for by a click, and done as the page next draws: leaving it with
		// the route as it stands, or as it was before the page.
		void Confirm() { doneClicked = true; }
		void Discard() { cancelClicked = true; }

		// Keeps what is being typed and lets go of the keyboard, as the page is
		// left or the window goes.
		void Leave();

		// On the window's draw, while this page is the one shown. `splitsWidth`
		// is how wide the route's splits stand.
		void Draw(unsigned int width, unsigned int height, unsigned int splitsWidth);

		// True once, when the page is done with: it was confirmed or discarded,
		// or the route is no longer there. `cancel` is whether a route just made
		// was discarded, and is to go.
		bool TakeDone(bool& cancel);

		bool OnKey(bool up, BYTE key);

		std::string GetStatus() const { return status; }

	private:
		// The page: the route's splits, a line, and the splits there are to add.
		// The splits' pane is as wide as the run page's routes were, so the line
		// does not move as the two pages change places.
		Drawing::Flexhook* root;
		Drawing::Flexhook* splits;

		// The route: its name and its splits.
		Drawing::Inputhook* nameBox;
		Drawing::Listhook* splitList;

		// The splits there are to add.
		Drawing::Inputhook* findBox;
		Drawing::Listhook* choiceList;

		std::string editing;	// the id of the route
		bool made = false;		// which was made for this page
		int split;				// the split of it picked, or -1
		int choice;				// or the row of what there is to add that is
		int splitPick, choicePick;	// the row of each list those were last put on
		std::string notice;		// why what was last asked for was not done
		bool done;
		bool doneClicked;
		bool cancelled = false;
		bool cancelClicked = false;

		// The route as it was last read.
		Splits::Route route;
		bool hasRoute;
		bool editable;
		std::string problem;	// why routes cannot be changed, or were not

		// And as it was first read, which is what discarding goes back to.
		Splits::Route began;
		bool hasBegan = false;

		// What each list was last given.
		std::vector<RaceRows::Row> splitRows;
		std::vector<RaceRows::Row> choiceRows;
		std::string find;		// what the box over the splits to add holds
		std::string choicesFor;	// the text choiceRows were made for
		bool choicesMade;
		bool foldOwed;			// the difficulties after the first have not been folded yet
		bool carries;			// the lists' rows can be carried

		std::string status;
		unsigned long long refreshedAt;

		bool nameWasFocused;
		bool nameWanted;		// the caret goes to the name once it is the route's
		bool cancelName;		// escape was pressed in the name box
		bool nameSubmitted = false;	// enter was
		bool escapeHeld;

		bool columnsGiven;		// the lists have their columns, which wait for the first draw

		void TakeName();
		void CommitName();
		void DropName();
		void TakeFind();
		void TakePicks();
		void TakeButtons();
		void Revert();

		// Makes a change that says which split it is to by its place, so only to
		// the route as it is shown. One changed elsewhere since is read again
		// in place of it. Answers whether the change was made.
		bool EditRoute(const std::function<void(Splits::Route&)>& change);
		void SplitDropped(const Drawing::ListDrop& drop);
		void RemoveSplit(int row);
		void AddChoice(int row, unsigned int at);
		void Pick(int newSplit);
		void Changed();

		void Refresh();
		void RefreshChoices();
		void UpdateTexts();
		void KeepPicks();
};
