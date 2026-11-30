#pragma once
#include <string>
#include <vector>
#include "../../Drawing.h"
#include "RaceRows.h"
#include "SplitRoute.h"

// The race window while a route is being changed, in two parts with a rule
// between them. On the left the route: its name in a box to type over, its
// splits in the order they are run in, and under them what is done to the one
// picked out. On the right the splits there are to add, under a box that
// narrows them and is where a level to add is typed.
//
// Every change is written as it is made. Done goes back to the run page.
class EditPage {
	public:
		explicit EditPage(Drawing::HookGroup* group);

		void SetShown(bool show);

		// Starts changing a route, by its id. `rename` puts the caret in its
		// name with all of it selected, as for a route just made.
		void Begin(const std::string& id, bool rename);

		// Keeps what is being typed and lets go of the keyboard, as the page is
		// left or the window goes.
		void Leave();

		// On the window's draw, while this page is the one shown. `splitsWidth`
		// is how wide the route's splits stand.
		void Draw(unsigned int width, unsigned int height, unsigned int splitsWidth);

		// True once, when the page is done with: Done was clicked, or the route
		// is no longer there.
		bool TakeDone();

		bool OnKey(bool up, BYTE key);

		std::string GetStatus() const { return status; }

	private:
		enum Action {
			ActNone,
			ActUp,
			ActDown,
			ActRemove,
			ActCount
		};

		// The page: the route's splits, a line, and the splits there are to add.
		// The splits' pane is as wide as the run page's routes were, so the line
		// does not move as the two pages change places.
		Drawing::Flexhook* root;
		Drawing::Flexhook* splits;
		Drawing::Flexhook* splitActions;

		// The route: its name, its splits, and what is done to the one picked.
		Drawing::Inputhook* nameBox;
		Drawing::Listhook* splitList;

		// The splits there are to add, and the way back.
		Drawing::Texthook* addTitle;
		Drawing::Buttonhook* doneButton;
		Drawing::Inputhook* findBox;
		Drawing::Listhook* choiceList;

		Drawing::Texthook* actions[ActCount];

		std::string editing;	// the id of the route
		int split;				// the split of it picked out, or -1
		std::string notice;		// why what was last asked for was not done
		bool done;
		bool doneClicked;

		// The route as it was last read.
		Splits::Route route;
		bool hasRoute;
		bool editable;

		// What each list was last given.
		std::vector<RaceRows::Row> splitRows;
		std::vector<RaceRows::Row> choiceRows;
		std::string find;		// what the box over the splits to add holds
		std::string choicesFor;	// the text choiceRows were made for
		bool choicesMade;
		bool foldOwed;			// the difficulties after the first have not been folded yet

		std::string status;
		int asked;				// the action clicked, until it is done
		unsigned long long refreshedAt;

		bool nameWasFocused;
		bool nameWanted;		// the caret goes to the name once it is the route's
		bool cancelName;		// escape was pressed in the name box
		bool nameSubmitted = false;	// enter was
		int choiceClicked = -1;	// the split to add that was clicked, not yet added
		bool escapeHeld;

		bool columnsGiven;		// the lists have their columns, which wait for the first draw

		void AddAction(Drawing::Flexhook* line, Action action, const char* text);

		void TakeName();
		void CommitName();
		void DropName();
		void TakeFind();
		void TakePicks();
		void AddChoice(const RaceRows::Row& row);
		void TakeAction();
		void Changed();

		void Refresh();
		void RefreshChoices();
		void UpdateTexts();
		void KeepPicks();
};
