#pragma once
#ifdef BH_AGENT

#include <atomic>
#include "../Accounts/AccountPanel.h"
#include "../Window/WindowModule.h"

// The gallery: every control BH's windows are built from, in each state it can
// be put in, on one window. Built only into the agent build (BHAgent=true),
// where a scenario photographs it to see the whole of the design system at once
// rather than hunting each control down in the window that happens to use it.
class GalleryWindow : public WindowModule {
	private:
		// Whether the footer is showing something in hand, in place of what was
		// changed.
		std::atomic<bool> inHand;

	protected:
		std::vector<ChatCommand> GetOwnCommands();
		std::string GetUpdated();
		void RevertUpdates();

	public:
		GalleryWindow() : WindowModule("Gallery", "Show Gallery", "None"), inHand(false) {};

		void OnLoad();
		void OnDraw();
};

// The accounts panel as the login screen draws it, in a game, over accounts that
// are made up. The login screen is the one place a scenario cannot get to, so
// this is where it sees the panel, built from the same class at the same size.
//
// `.accountspreview NAME PASSWORD` stands in for what would be typed into the
// game's own boxes, with the password or both left off for a box left empty.
// Nothing here is read from or written to the file of accounts.
class AccountsPreviewWindow : public WindowModule, public AccountActions {
	private:
		AccountStore accounts;
		std::string typedName, typedPassword;

	protected:
		std::vector<ChatCommand> GetOwnCommands();

	public:
		AccountsPreviewWindow() :
			WindowModule("Accounts Preview", "Show Accounts Preview", "None") {};

		void OnLoad();
		void OnUserInput(const wchar_t* msg, bool fromGame, bool* block);

		const AccountStore& Accounts() { return accounts; };
		bool InUse(const std::string& accountName);
		bool SignIn(const Account& account);
		std::string TypedAccountName() { return typedName; };
		unsigned int TypedPasswordLength() { return (unsigned int)typedPassword.length(); };
		bool SaveTyped() { return accounts.Save(typedName, typedPassword); };
		bool TypedIs(const Account& account) {
			return typedName == account.name && typedPassword == account.password;
		};
		bool SetRoster(const std::string& accountName, const std::string& roster) {
			return accounts.SetRoster(accountName, roster);
		};
		bool SetFavourite(const std::string& accountName, bool favourite) {
			return accounts.SetFavourite(accountName, favourite);
		};
		bool Forget(const std::string& accountName) { return accounts.Forget(accountName); };
};

#endif
