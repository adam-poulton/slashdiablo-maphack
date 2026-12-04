#pragma once
#include <string>
#include <vector>
#include "../Window/UIPanel.h"
#include "Session.h"
#include "SessionRows.h"

namespace Drawing {
	class Tabhook;
}

// The session window's sessions, in two parts with a rule between them, as the
// race window is laid out. On the left the sessions there are: the one being
// played, and under it the ones that are over, which a box over them narrows.
// The one lit is the one shown on the right, under whose it was and when it
// began: its overview, its games, its kills or its drops, whichever tab is
// picked, which stays picked from one session to the next.
class SessionPanel : public UIPanel {
	public:
		explicit SessionPanel(Drawing::UI* ui);
		~SessionPanel();

		void OnDraw();
		void OnOpen();
		void OnClose();
		bool OnKey(bool up, BYTE key);

		// The window's search box is over the tab showing, and not the sessions.
		void Search(const std::string& text);
		std::string GetSearchPlaceholder();
		std::string GetStatus() { return status; }

		unsigned int GetMinWidth();
		unsigned int GetMinHeight();

	private:
		enum Tab {
			TabOverview,
			TabGames,
			TabKills,
			TabDrops,
			TabCount
		};

		// A list of the session picked, and what it was last given.
		struct Table {
			Drawing::Listhook* list;
			std::vector<SessionRows::Row> pushed;
		};

		Drawing::UI* window;

		// The sessions, a line, and the one picked. The sessions' pane is as wide
		// as they ask.
		Drawing::Flexhook* root;
		Drawing::Flexhook* sidePane;

		Drawing::Inputhook* filterBox;
		Drawing::Listhook* sideList;
		Drawing::Emptyhook* sideHint;

		// Under the sessions: how many are kept, to choose, and how many there are.
		Drawing::Texthook* keptLabel;
		Drawing::Combohook* keptBox;
		Drawing::Texthook* saved;

		Drawing::Flexhook* head;
		Drawing::Texthook* who;
		Drawing::Texthook* began;
		Drawing::Buttonhook* newSession;
		Drawing::Tabhook* tabs;
		Drawing::Flexhook* pages[TabCount];
		Table tables[TabCount];		// the overview's is its first part, or all of it where there is room for one
		Table experience;			// the overview's second part, beside the first
		Drawing::Emptyhook* hint;	// why there is nothing to list

		Drawing::Dialoghook* confirm;

		Tab showing;
		bool hasSession;		// there is one to show, picked or being played
		std::string viewing;	// the log of the one picked, or "" for the one being played
		std::string search;		// what the window's search box holds
		std::string filter;		// and the box over the sessions
		std::string status;

		// The sessions the filter leaves, as the list was last given them.
		std::vector<SessionRows::Row> sideRows;
		int pickedRow;			// the row of the one shown, or -1
		int lit;				// the row the list was last left on, or -1
		bool revealPick;		// scroll the list to the one shown

		bool overviewSplit;		// the overview's two parts are side by side
		bool wantsNew;			// the button was clicked
		bool columnsGiven;		// the lists have their columns, which wait for the first draw
		unsigned int sideWidth;
		unsigned int sideInset;
		unsigned int startedWidth;
		unsigned int sessionsWidth;		// what the sessions' text asks
		unsigned long long refreshedAt;

		void ShowTab(unsigned int picked);
		void ToTop();

		void TakeFilter();
		void TakePick();
		void TakeNew();

		void Refresh();
		void MeasureSessions();
		void FitSide();
		void InsetSessions();
		void FitOverview(unsigned int width);
		void ClearReading();
		void KeepPick();

		// Gives a table its rows, and says whether there are any.
		static bool Push(Table& table, const std::vector<SessionRows::Row>& rows);
};
