#ifdef BH_AGENT

#include "GalleryWindow.h"
#include "../../BH.h"
#include "../Accounts/Accounts.h"
#include "GalleryPanels.h"

// What a window nobody has sized yet opens at: the controls' grid, whole.
#define GALLERY_WINDOW_WIDTH	660
#define GALLERY_WINDOW_HEIGHT	400

void GalleryWindow::OnLoad() {
	// Away until it is asked for, where every other window starts as a bar on
	// screen: a scenario that is not about the gallery finds BH as a player has it.
	BH::config->ReadToggle("Show Gallery", "None", false, Toggles["Show Gallery"]);

	CreateUI("Gallery", "Gallery", GALLERY_WINDOW_WIDTH, GALLERY_WINDOW_HEIGHT, false);
	GetUI()->EnableFooterInHand("Discard", "Confirm", [this]() { inHand = false; },
		[this]() { inHand = false; });

	AddPanel(new GalleryControlsPanel(GetUI()));
	AddPanel(new GalleryListsPanel(GetUI()));
	AddPanel(new GalleryTokensPanel(GetUI()));
	AddPanel(new GalleryLayoutPanel(GetUI()));
	AddPanel(new GalleryMorePanel(GetUI()));
	AddPanel(new GalleryTablePanel(GetUI()));
}

// The footer as it is once something has been changed. Nothing here has been, so
// it stays.
std::string GalleryWindow::GetUpdated() {
	return "Settings updated";
}

// Its button turns the footer to what it shows of something in hand, and either
// button of that turns it back.
void GalleryWindow::RevertUpdates() {
	inHand = true;
}

void GalleryWindow::OnDraw() {
	WindowModule::OnDraw();
	if (!IsOpen())
		return;
	Lock();
	GetUI()->SetFooterInHand(inHand ? "New rule" : "");
	Unlock();
}

std::vector<ChatCommand> GalleryWindow::GetOwnCommands() {
	return {
		{ "gallery", {}, "", "Opens the gallery of BH's controls" },
	};
}

void AccountsPreviewWindow::OnLoad() {
	BH::config->ReadToggle("Show Accounts Preview", "None", false, Toggles["Show Accounts Preview"]);

	// A favourite, two labels and an account in neither, one of them in use.
	const char* kept[][2] = {
		{ "Hammerdin", "Ladder" }, { "LightSorc", "Ladder" }, { "MuleOne", "Mules" },
		{ "MuleTwo", "Mules" }, { "Trapsin", "" },
	};
	for (const auto& one : kept) {
		accounts.Save(one[0], "password");
		accounts.SetRoster(one[0], one[1]);
	}
	accounts.SetFavourite("Hammerdin", true);

	CreateUI("Accounts", "AccountsPreview", ACCOUNTS_WINDOW_WIDTH, ACCOUNTS_WINDOW_HEIGHT, false);
	GetUI()->SetFixedSize(ACCOUNTS_WINDOW_WIDTH, ACCOUNTS_WINDOW_HEIGHT);
	SetFocusSearchOnOpen(false);
	AddPanel(new AccountPanel(GetUI(), this));
}

std::vector<ChatCommand> AccountsPreviewWindow::GetOwnCommands() {
	return {
		{ "accountspreview", {}, "<account> <password>", "Opens the accounts panel over made up accounts" },
	};
}

// What follows the command is what the game's two boxes are taken to hold.
void AccountsPreviewWindow::OnUserInput(const wchar_t* msg, bool fromGame, bool* block) {
	*block = true;
	const std::string text = ReadCommandArgument(msg);
	const size_t space = text.find(' ');
	typedName = text.substr(0, space);
	typedPassword = space == std::string::npos ? std::string() : text.substr(space + 1);
	ShowWindow(true);
}

bool AccountsPreviewWindow::InUse(const std::string& accountName) {
	return accountName == "MuleOne";
}

// Said rather than done, there being no realm to sign in to.
bool AccountsPreviewWindow::SignIn(const Account& account) {
	Drawing::Toasthook::Show("Signing in as " + account.name);
	return true;
}

#endif
