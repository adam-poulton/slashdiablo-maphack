#include "SessionWindow.h"
#include "../../Common.h"
#include "../../D2Helpers.h"
#include "../../StringUtil.h"
#include "../Settings/SettingsRegistry.h"
#include "HudLayout.h"
#include "HudPanel.h"
#include "SessionPanel.h"

// What a window nobody has sized yet opens at.
#define SESSION_WINDOW_WIDTH	780
#define SESSION_WINDOW_HEIGHT	440

void SessionWindow::OnLoad() {
	LoadConfig();

	RegisterToggleKey(Settings::Category::Input, "Session window",
		"Opens the session window: what this sitting has come to, its games, and "
		"the sessions before it. "
		"Bound to nothing, it is still reached by typing .session in chat.");

	CreateTool("Session", "Session", SESSION_WINDOW_WIDTH, SESSION_WINDOW_HEIGHT);
	// One box for whatever is shown, saying what it searches.
	// The caret stays out of it on opening: the window is opened to be read,
	// often in the middle of a game.
	GetUI()->EnableSearch("Search");
	SetFocusSearchOnOpen(false);
	SetSearchEveryPanel(false);

	AddPanel(new SessionPanel(GetUI()));
	hud = new HudPanel(GetUI());
	AddPanel(hud);

	// What the HUD tab changes: the figures of each view, and the HUD's own
	// settings, which are in the settings window as well.
	SetEdits([](const Settings::Descriptor& setting) {
		const std::string hudKeys = "Session HUD";
		return setting.category == Settings::Category::Hud ||
			(setting.category == Settings::Category::Display &&
				setting.key.compare(0, hudKeys.size(), hudKeys) == 0);
	});
}

// The sessions are only looked through, so nothing is said beside them.
std::string SessionWindow::GetUpdated() {
	return GetFrontPanel() == hud ? HudWindow::GetUpdated() : "";
}

std::vector<ChatCommand> SessionWindow::GetOwnCommands() {
	return {
		{ "session", {}, "<new>", "Opens the session window" },
		{ "hud", {}, "<view|move>", "Changes or moves the HUD" },
	};
}

// A window opened again is opened on the session being played, not on whichever
// past one was last looked through.
void SessionWindow::OnOpenStateChanged(bool open) {
	if (!open && !IsAside())
		Session::ViewPast("");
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
