#include "SessionWindow.h"
#include "../../Common.h"
#include "../../D2Helpers.h"
#include "../../StringUtil.h"
#include "../Settings/SettingsRegistry.h"
#include "HudLayout.h"
#include "HudPanel.h"
#include "Session.h"
#include "SessionPanel.h"

// What a window nobody has sized yet opens at.
#define SESSION_WINDOW_WIDTH	780
#define SESSION_WINDOW_HEIGHT	420

void SessionWindow::OnLoad() {
	LoadConfig();

	RegisterToggleKey(Settings::Category::Input, "Session window",
		"Opens the session window: what this sitting has come to, its games, and "
		"the sessions before it. "
		"Bound to nothing, it is still reached by typing .session in chat.");

	CreateUI("Session", "Session", SESSION_WINDOW_WIDTH, SESSION_WINDOW_HEIGHT);
	// One box for whatever is shown, saying what it searches.
	// The caret stays out of it on opening: the window is opened to be read,
	// often in the middle of a game.
	GetUI()->EnableSearch("Search");
	SetFocusSearchOnOpen(false);
	SetSearchEveryPanel(false);

	AddPanel(new SessionPanel(GetUI()));
	AddPanel(new HudPanel(GetUI()));
}

std::vector<ChatCommand> SessionWindow::GetOwnCommands() {
	return {
		{ "session", {}, "<new>", "Opens the session window" },
		{ "hud", {}, "<view|move>", "Changes or moves the HUD" },
	};
}

// The window stands where the HUD may be or be wanted, so it is put away while the
// HUD is placed, however that was asked for, and comes back on the tab it was on.
// Opening it meanwhile is being done with the placing.
void SessionWindow::OnLoop() {
	const bool placing = Session::IsHudBeingPlaced();
	if (aside && (!placing || IsOpen())) {
		aside = false;
		Session::RequestHudPlacing(false);
		ShowWindow(true);
	} else if (placing && IsOpen()) {
		aside = true;
		ShowWindow(false);
	}
	WindowModule::OnLoop();
}

// A window opened again is opened on the session being played, not on whichever
// past one was last looked through. And the HUD's figures and look changed here
// are settings, written as the window goes so that they are not left as unsaved
// work for the settings window to offer to revert.
void SessionWindow::OnOpenStateChanged(bool open) {
	if (open)
		return;
	if (!aside)
		Session::ViewPast("");
	Settings::Persist();
}

void SessionWindow::OnUserInput(const wchar_t* msg, bool fromGame, bool* block) {
	const std::string asked = ToLower(ReadCommandArgument(msg));

	if (GetInvokedCommand() == "hud") {
		*block = true;
		if (!Session::IsEnabled()) {
			Print("\377c4Session:\377c0 the session tracker is off.");
			return;
		}
		if (asked == "move") {
			Session::RequestHudPlacing(true);
			return;
		}
		const HudLayout::View view = HudLayout::ViewNamed(asked);
		if (view == HudLayout::ViewCount) {
			std::string views;
			for (int each = 0; each < HudLayout::ViewCount; each++)
				views += std::string(each ? ", " : "") + ToLower(HudLayout::NameOf((HudLayout::View)each));
			Print("\377c4Session:\377c0 .hud takes a view (%s) or move.", views.c_str());
			return;
		}
		Session::RequestHudView(view);
		return;
	}

	if (asked == "new") {
		*block = true;
		Session::RequestNew();
		Print("\377c4Session:\377c0 started a new session.");
		return;
	}

	WindowModule::OnUserInput(msg, fromGame, block);
}
