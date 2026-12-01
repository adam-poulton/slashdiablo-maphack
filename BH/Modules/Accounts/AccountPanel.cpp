#include "AccountPanel.h"
#include "../../StringUtil.h"

using namespace Drawing;

#define AP_IN_USE_GAP		Tokens::Space::XS	// account name to what is said after it

// How often the claims other clients hold are asked about again, in
// milliseconds. Slow enough that a panel left open costs nothing, and quick
// enough that another client signing in marks the account here while the player
// is still reading the list.
#define AP_CLAIM_POLL_MS	500

// What the label box is built at, before a container has said how wide it is.
// Wider than the padding it subtracts, so GetCharacterLimit() cannot underflow
// if anything asks first.
#define AP_ROSTER_BOX_SEED	96

namespace {

// What a right click on an account offers, in the order the menu lists them.
enum MenuChoice { ChoiceLabel, ChoiceFavourite, ChoiceForget };

Texthook* AddText(HookGroup* group, TextColor color, const char* text) {
	Texthook* hook = new Texthook(group, 0, 0, "%s", text);
	hook->SetColor(color);
	return hook;
}

// A hook that draws nothing and is here only to hear the keyboard.
//
// A panel's keys normally reach it through its window, which is driven by a
// module event raised only inside a game. A hook is offered keys wherever it is
// drawn, so on the login screen this is the only way a panel hears one at all.
//
// It answers only while an account is in hand, which leaves both keys to the
// game the rest of the time: enter on the login screen signs in, and that must
// go on working while the panel is merely being read.
class EditKeyListener : public Hook {
	private:
		AccountPanel* panel;

	public:
		EditKeyListener(HookGroup* group, AccountPanel* panel) :
			Hook(group, 0, 0), panel(panel) {};

		unsigned int GetXSize() { return 0; };
		unsigned int GetYSize() { return 0; };
		void OnDraw() {};

		// Enter finishes and keeps, escape finishes and does not. Enter is heard
		// here as well as by the box, because the box only hears it while it
		// holds the caret and an edit can be finished after clicking out of it.
		// Either is done with the other queued events: finishing an edit rereads
		// the file and lists the rows again.
		bool OnKey(bool up, BYTE key, LPARAM lParam) {
			if (up || !panel->IsEditing())
				return false;
			AccountPanel* editing = panel;
			if (key == VK_RETURN) {
				Post([editing]() { editing->CommitAndClose(); });
				return true;
			}
			if (key == VK_ESCAPE) {
				Post([editing]() { editing->StopEditing(); });
				return true;
			}
			return false;
		};
};

}  // namespace

AccountPanel::AccountPanel(UI* ui, AccountActions* actions) :
		UIPanel("Accounts", ui),
		actions(actions),
		columnsGiven(false),
		needsRefresh(true),
		foldOnPush(true),
		lastClaimPoll(0) {
	typedef Flexhook::Rule Rule;

	// On the screen the window is drawn on, which for this one is the menus'.
	menu = new Menuhook(ui->GetVisibility());
	confirm = new Dialoghook(ui->GetVisibility());

	// Built here and measured nowhere: every control is created without asking
	// the game how wide anything is. The columns wait for the first draw, which
	// is on the thread allowed to ask.
	root = new Flexhook(tab, Flexhook::Column);
	root->SetPadding(UI_CONTENT_MARGIN, Tokens::Space::XS, UI_CONTENT_MARGIN, Tokens::Space::S);

	list = root->Add(new Listhook(root->GetContent(), 0, 0, 0, 0), Rule::Grow());
	list->SetOnRowClicked([this](int row) { OnRowClicked(row); });
	list->SetOnRowRightClicked([this](int row) { OnRowRightClicked(row); });

	root->AddSpace(Tokens::Space::S);
	root->AddDivider();
	root->AddSpace(Tokens::Space::S);

	// The band. Each of its three rows is as tall as the tallest thing either
	// state of the band puts on it, whatever it is showing.
	Flexhook* band = root->Add(new Flexhook(root->GetContent(), Flexhook::Column));
	band->SetGap(Tokens::Space::XS);

	// The box has this row to itself and takes all of it: the label cannot be
	// scrolled, so width is the only thing deciding how much of it can be read.
	// The text standing in its place with nothing in hand is centred on the
	// box's line.
	Flexhook* first = band->Add(new Flexhook(band->GetContent(), Flexhook::Row));
	first->SetAlign(Flex::AlignCenter);
	rosterBox = first->Add(new Inputhook(first->GetContent(), 0, 0, AP_ROSTER_BOX_SEED, ""),
		Rule::Grow());
	// Label, not roster, which is the word for it everywhere the player reads it.
	rosterBox->SetPlaceholder("Label");
	rosterBox->SetSelectOnFocus(true);
	rosterBox->SetCompact(true);
	rosterBox->SetOnSubmit([this]() { CommitAndClose(); });
	rosterBox->SetActive(false);
	band->SetRule(first, Rule::Fixed((int)rosterBox->GetYSize()));
	hintLabel = first->Add(AddText(first->GetContent(), Tokens::Text::Muted,
		"Right click an account to edit"), Rule::Grow());
	hintLabel->SetFitted(true);
	hintLabel->SetActive(false);

	// The account the band is about, from hand or from the game's own boxes.
	// Silver, not gold, which is for what can be clicked: it only names the
	// account the label is for.
	Flexhook* second = band->Add(new Flexhook(band->GetContent(), Flexhook::Row),
		Rule::Fixed(BodyTextHeight));
	inHandLabel = second->Add(AddText(second->GetContent(), Tokens::Text::Value, ""), Rule::Grow());
	inHandLabel->SetFitted(true);
	inHandLabel->SetActive(false);
	captureLabel = second->Add(AddText(second->GetContent(), Tokens::Text::Muted, ""), Rule::Grow());
	captureLabel->SetFitted(true);
	captureLabel->SetActive(false);

	// What the band is for, at the end of its last row: keeping what is typed,
	// or finishing with the account in hand. Never both at once.
	Flexhook* third = band->Add(new Flexhook(band->GetContent(), Flexhook::Row),
		Rule::Fixed(Tokens::Size::Control));
	third->SetAlign(Flex::AlignCenter);
	keepHint = third->Add(AddText(third->GetContent(), Tokens::Text::Muted,
		"Enter a password to save"));
	keepHint->SetActive(false);
	third->AddSpace(0, 1);
	keepAction = third->Add(new Buttonhook(third->GetContent(), 0, 0, Tokens::Size::Control,
		std::string("Save this account")));
	keepAction->SetVariant(Buttonhook::Primary);
	keepAction->SetOnClick([this]() { OnKeepClicked(); });
	keepAction->SetActive(false);
	// The same as pressing enter, so that the mouse and the keyboard finish an
	// edit the same way.
	doneAction = third->Add(new Buttonhook(third->GetContent(), 0, 0, Tokens::Size::Control,
		std::string("Done")));
	doneAction->SetVariant(Buttonhook::Primary);
	doneAction->SetOnClick([this]() { CommitAndClose(); });
	doneAction->SetActive(false);

	// Owned by the tab like every other hook here, so it goes when the panel does.
	new EditKeyListener(tab, this);
}

AccountPanel::~AccountPanel() {
	delete menu;
	delete confirm;
}

// The columns, said once, on the first frame drawn. Setting them measures text.
void AccountPanel::ApplyColumns() {
	std::vector<ListColumn> columns;
	// The name, and after it whether the account is signed in somewhere else.
	// The second column flows from the end of the first rather than standing in
	// a column of its own: a column at a fixed offset is either wasted width on
	// every row that has nothing to say or off the end of a narrow panel, and
	// this panel is narrow. Both lift under the mouse, the whole row being one
	// thing to click, and each one rung brighter so the two stay told apart and
	// the lift reads as one gesture.
	//
	// The panel spends four colours and each means one thing: gold is something
	// to click, white is the mouse, silver is an account name at rest, and grey
	// is text there is nothing to do with.
	columns.push_back(ListColumn("", 0, 1, 0, Tokens::Text::Value, Tokens::Text::Selected));
	ListColumn inUse("", 0, 0, AP_IN_USE_GAP, Tokens::Text::Muted, Tokens::Text::Value, true);
	inUse.badge = true;
	columns.push_back(inUse);
	list->SetColumns(columns);
}

const AccountRow* AccountPanel::RowAt(int row) {
	if (row < 0 || row >= (int)rows.size())
		return NULL;
	if (rows[row].heading)
		return NULL;
	return &rows[row];
}

void AccountPanel::PushRows() {
	rows = BuildAccountRows(actions->Accounts(),
		[this](const std::string& name) { return actions->InUse(name); });

	std::vector<ListRow> listRows;
	listRows.reserve(rows.size());
	for (unsigned int i = 0; i < rows.size(); i++) {
		std::vector<std::string> cells;
		cells.push_back(rows[i].label);
		// A claim is advice rather than a refusal, so it is said after the name
		// rather than drawn as though the row were switched off.
		cells.push_back(rows[i].inUse ? "in use" : "");
		listRows.push_back(ListRow(cells, rows[i].heading));
	}
	list->SetRows(listRows);

	// Whatever was in hand may have just been forgotten, here or in another
	// client, leaving the band nothing to act on.
	if (!inHand.empty() && actions->Accounts().Find(inHand) == NULL)
		TakeInHand(std::string());

	FoldGroups();
	// The one in hand was taken there by the panel itself where it was just
	// kept, and its row may be in a label that is folded.
	Reveal(inHand);
	Reveal(revealOnPush);
	revealOnPush.clear();
}

// The marks go stale on their own: a client signing in or out says nothing to the
// others, so the only way to learn of it is to ask again. Asking opens and closes
// a mutex per account, which is cheap rather than free, hence the timer.
//
// The rows are listed again only where an answer moved, so a panel with nothing
// signing in around it is left alone.
void AccountPanel::PollClaims() {
	unsigned long now = (unsigned long)GetTickCount();
	if (lastClaimPoll != 0 && (now - lastClaimPoll) < AP_CLAIM_POLL_MS)
		return;
	lastClaimPoll = now;

	for (unsigned int i = 0; i < rows.size(); i++) {
		if (rows[i].heading)
			continue;
		if (actions->InUse(rows[i].account) != rows[i].inUse) {
			PushRows();
			return;
		}
	}
}

// Once, on the first push with anything in it. Rows are pushed again for every
// mark, label and account kept, so refolding each time would shut a group under
// the player as they worked in it.
//
// A first push with no headings spends the fold anyway, which is what leaves a
// label made later arriving open.
void AccountPanel::FoldGroups() {
	if (!foldOnPush || rows.empty())
		return;
	foldOnPush = false;

	for (unsigned int i = 0; i < rows.size(); i++) {
		if (rows[i].heading && !rows[i].favourites)
			list->SetGroupFolded((int)i, true);
	}
}

// Opens the group an account's row is in, so the row can be seen.
void AccountPanel::Reveal(const std::string& accountName) {
	if (accountName.empty())
		return;

	for (unsigned int i = 0; i < rows.size(); i++) {
		if (rows[i].heading || rows[i].account != accountName)
			continue;
		int group = list->GetGroupRowFor((int)i);
		if (group >= 0)
			list->SetGroupFolded(group, false);
		return;
	}
}

// Keeps whatever label was typed and lets the account go. The label is only
// written where it differs from the one already kept, so finishing without
// having changed anything writes nothing and costs no reread.
void AccountPanel::CommitAndClose() {
	if (!IsEditing())
		return;
	const Account* held = actions->Accounts().Find(inHand);
	if (held) {
		std::string typed = Trim(rosterBox->GetText());
		if (typed != Trim(held->roster) && actions->SetRoster(inHand, typed))
			Refresh();
	}
	TakeInHand(std::string());
}

void AccountPanel::TakeInHand(const std::string& accountName) {
	inHand = accountName;
	rosterBox->SetFocused(false);

	const Account* held = inHand.empty() ? NULL : actions->Accounts().Find(inHand);
	rosterBox->SetText("%s", held ? held->roster.c_str() : "");
}

bool AccountPanel::SigningIn() {
	if (signingIn.empty())
		return false;
	const Account* signing = actions->Accounts().Find(signingIn);
	if (signing && actions->TypedIs(*signing))
		return true;
	signingIn.clear();
	return false;
}

// Says which of the band's parts are there and what each reads. A part that is
// put away takes no room, and the containers close up over it.
void AccountPanel::UpdateBand() {
	if (SigningIn())
		return;

	const Account* held = inHand.empty() ? NULL : actions->Accounts().Find(inHand);
	const bool editing = (held != NULL);

	const std::string typed = Trim(actions->TypedAccountName());
	const unsigned int passwordLength = actions->TypedPasswordLength();
	const bool offering = !editing && !typed.empty();

	rosterBox->SetActive(editing);
	inHandLabel->SetActive(editing);
	doneAction->SetActive(editing);

	// Nothing to right click while nothing is kept, so the row that says to is
	// left out until there is.
	hintLabel->SetActive(!editing && actions->Accounts().Count() > 0);
	captureLabel->SetActive(!editing);

	// The offer is always there to be read, and only a button once there is
	// something worth writing. An account with no password signs nobody in, so
	// offering to keep one would be offering to keep nothing.
	keepHint->SetActive(offering && passwordLength == 0);
	keepAction->SetActive(offering && passwordLength > 0);

	if (editing) {
		inHandLabel->SetText("%s", held->name.c_str());
		return;
	}

	// Nothing in hand, so the band says what the game's own boxes are holding and
	// what can be done with it. A password is shown as one star per character:
	// enough to see that it is being read, and nothing more than that.
	if (typed.empty()) {
		captureLabel->SetColor(Tokens::Text::Muted);
		captureLabel->SetText("Type a new account below");
		return;
	}
	if (passwordLength == 0) {
		captureLabel->SetColor(Tokens::Text::Muted);
		captureLabel->SetText("%s", typed.c_str());
		return;
	}

	std::string stars(passwordLength, '*');
	captureLabel->SetColor(Tokens::Text::Value);
	captureLabel->SetText("%s  %s", typed.c_str(), stars.c_str());
	keepAction->SetLabel(actions->Accounts().Find(typed) ? "Save new password" : "Save this account");
}

void AccountPanel::OnDraw() {
	if (!columnsGiven) {
		columnsGiven = true;
		ApplyColumns();
	}
	root->Resize(tab->GetXSize(), tab->GetYSize());

	if (needsRefresh) {
		needsRefresh = false;
		PushRows();
	} else {
		PollClaims();
	}

	UpdateBand();
}

// A sign-in that brings the login screen back, having been refused, is over:
// the band says again what the boxes hold.
void AccountPanel::OnOpen() {
	Refresh();
	TakeInHand(std::string());
	signingIn.clear();
}

void AccountPanel::OnClose() {
	TakeInHand(std::string());
	signingIn.clear();
	list->ClearSelection();
	menu->Close();
	confirm->Close();
}

std::string AccountPanel::GetStatus() {
	unsigned int kept = actions->Accounts().Count();
	if (kept == 0)
		return "Nothing kept yet";

	unsigned int inUse = 0;
	for (unsigned int i = 0; i < rows.size(); i++) {
		if (!rows[i].heading && rows[i].inUse)
			inUse++;
	}

	char said[64];
	if (inUse > 0)
		sprintf_s(said, "%u accounts, %u in use", kept, inUse);
	else
		sprintf_s(said, "%u accounts", kept);
	return std::string(said);
}

// A left click signs in as the account it landed on, and is the whole of what a
// left click on a row ever does.
void AccountPanel::OnRowClicked(int clicked) {
	const AccountRow* row = RowAt(clicked);
	if (!row)
		return;
	// Kept selected, so clicking the same row twice signs in twice rather than
	// letting go of the highlight on the second click.
	list->SetSelectedRow(clicked);
	const Account* account = actions->Accounts().Find(row->account);
	if (account && actions->SignIn(*account))
		signingIn = account->name;
}

// Opened where the mouse is, which is on the row it is about.
void AccountPanel::OnRowRightClicked(int clicked) {
	const AccountRow* row = RowAt(clicked);
	const Account* account = row ? actions->Accounts().Find(row->account) : NULL;
	if (!account)
		return;

	menuAccount = account->name;
	std::vector<MenuItem> choices;
	choices.push_back(MenuItem("Edit label"));
	choices.push_back(MenuItem(account->favourite ? "Unfavourite" : "Favourite"));
	choices.push_back(MenuItem("Forget", true, true));
	const int x = Hook::GetMouseX(), y = Hook::GetMouseY();
	menu->Open(x > 0 ? (unsigned int)x : 0, y > 0 ? (unsigned int)y : 0, choices,
		[this](unsigned int choice) { OnMenuPicked(choice); });
}

void AccountPanel::OnMenuPicked(unsigned int choice) {
	// Forgotten by another client while the menu was up.
	const Account* account = actions->Accounts().Find(menuAccount);
	if (!account)
		return;

	if (choice == ChoiceLabel) {
		// Asked for by name, so the caret goes straight to the box and what is
		// there is selected to be typed over.
		TakeInHand(menuAccount);
		rosterBox->SetActive(true);
		rosterBox->SelectAll();
		rosterBox->SetFocused(true);
		return;
	}

	if (choice == ChoiceFavourite) {
		if (actions->SetFavourite(menuAccount, !account->favourite)) {
			revealOnPush = menuAccount;
			Refresh();
		}
		return;
	}

	if (choice == ChoiceForget) {
		const std::string forgetting = menuAccount;
		confirm->Ask("Forget " + forgetting + "?",
			"BH forgets its password and label. The account itself is not touched.",
			"Forget", true, [this, forgetting]() {
				if (actions->Forget(forgetting))
					Refresh();
			});
	}
}

void AccountPanel::OnKeepClicked() {
	if (actions->SaveTyped()) {
		Refresh();
		// Taken in hand, a name just kept being the one a roster is about to be
		// typed for.
		TakeInHand(Trim(actions->TypedAccountName()));
	}
}
