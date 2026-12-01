#pragma once
#include <string>
#include <vector>
#include "../../Drawing.h"
#include "../Window/UIPanel.h"
#include "AccountRows.h"
#include "AccountStore.h"

// What the accounts panel is given to work with: the accounts as they are, and
// the things it can ask to have done to them.
//
// Implemented by the module, so the panel holds nothing of the file it is kept
// in, nothing of the claims other clients hold, and nothing of the game's own
// boxes. Every one of these can fail, and each says whether it did rather than
// leaving the panel to guess.
class AccountActions {
	public:
		virtual ~AccountActions() {};

		virtual const AccountStore& Accounts() = 0;
		virtual bool InUse(const std::string& accountName) = 0;

		// Fills the game's boxes and presses. What the player asked for by
		// clicking, and never done for any other reason: ADR 0009.
		virtual bool SignIn(const Account& account) = 0;

		// What is typed into the game's own boxes at this moment. The password is
		// answered as a length and never as itself: the panel says how much of it
		// has been typed and has no use for the rest of it.
		virtual std::string TypedAccountName() = 0;
		virtual unsigned int TypedPasswordLength() = 0;
		virtual bool SaveTyped() = 0;

		// Whether the game's boxes hold exactly this account's name and password.
		// Answered as a yes or no, so the password stays out of the panel here too.
		virtual bool TypedIs(const Account& account) = 0;

		virtual bool SetRoster(const std::string& accountName, const std::string& roster) = 0;
		virtual bool SetFavourite(const std::string& accountName, bool favourite) = 0;
		virtual bool Forget(const std::string& accountName) = 0;
};

// The accounts, drawn on the login screen: the favourites, then the rosters, and
// a row for each account. Clicking a row signs in as it and does nothing else,
// ever. Right clicking one opens a menu of what can be done to it: label it,
// mark or unmark it as a favourite, or forget it, which is asked about first.
//
// The band below the list says what the game's own boxes are holding and offers
// to keep it, or holds the box a label is typed into while an account is in
// hand. It is the same height either way, so the list never moves under the
// cursor as the panel changes what it is offering.
class AccountPanel : public UIPanel {
	private:
		AccountActions* actions;

		Drawing::Flexhook* root;
		Drawing::Listhook* list;

		// The band below the list, with an account in hand, in row order.
		Drawing::Inputhook* rosterBox;
		Drawing::Texthook* inHandLabel;
		Drawing::Buttonhook* doneAction;

		// The same band with nothing in hand, row for row. The last row is the
		// offer to keep what is typed, or what is still missing before it can be.
		Drawing::Texthook* hintLabel;
		Drawing::Texthook* captureLabel;
		Drawing::Texthook* keepHint;
		Drawing::Buttonhook* keepAction;

		// What a right click on a row opens, and what asks before an account is
		// forgotten. On the screen rather than in the window, which both are
		// drawn over.
		Drawing::Menuhook* menu;
		Drawing::Dialoghook* confirm;

		// The account the menu was opened on. Held by name, as the one in hand is.
		std::string menuAccount;

		std::vector<AccountRow> rows;

		// The account the band acts on, and empty where nothing is in hand. Held
		// by name rather than by row, so that rows being pushed again for a
		// change does not move what the player was working on.
		std::string inHand;

		// The account a click on its row is signing in as, and empty otherwise.
		// While the game's boxes still hold what the click wrote into them, the
		// band is left as it was: redrawn, it would read that account back out of
		// the boxes and offer to save it for the frames until the screen changes.
		std::string signingIn;

		// An account whose group is opened when the rows are next listed: one
		// whose favourite mark has just moved it, perhaps into a folded label.
		std::string revealOnPush;

		bool columnsGiven;
		bool needsRefresh;

		// Whether the groups are still owed their one collapse.
		bool foldOnPush;

		// When the claims other clients hold were last asked about, so that the
		// list is not asked on every frame.
		unsigned long lastClaimPoll;

		void ApplyColumns();
		void PushRows();

		// Asks again which accounts other clients hold, and lists the rows again
		// where the answer moved. On a timer rather than every frame: a client
		// signing in or out says nothing to the others, so the only way to notice
		// is to look.
		void PollClaims();

		// Run in this order after the rows are listed: the collapse must not shut
		// a group a reveal is about to open.
		void FoldGroups();
		void Reveal(const std::string& accountName);

		void TakeInHand(const std::string& accountName);

		// Whether a sign-in from a row is still in flight, letting go of it once
		// the boxes stop holding the account it wrote.
		bool SigningIn();
		void UpdateBand();

		// The account one row stands for, or nothing for a heading or a row that
		// is no longer there.
		const AccountRow* RowAt(int row);

		void OnRowClicked(int row);
		void OnRowRightClicked(int row);
		void OnMenuPicked(unsigned int choice);
		void OnKeepClicked();

	public:
		AccountPanel(Drawing::UI* ui, AccountActions* actions);
		~AccountPanel();

		// Asks for the rows to be listed again, for a change another client made.
		// Takes effect on the next draw rather than at once, which is what lets it
		// be called from wherever the change was noticed.
		void Refresh() { needsRefresh = true; };

		// Whether an account is in hand, and the two ways of finishing with it.
		// Enter and Done keep the label that was typed; escape does not.
		bool IsEditing() { return !inHand.empty(); };
		void CommitAndClose();
		void StopEditing() { TakeInHand(std::string()); };

		void OnDraw();
		void OnOpen();
		void OnClose();
		std::string GetStatus();
};
